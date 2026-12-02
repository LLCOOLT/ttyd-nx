#include "scene/scenes/c_load.h"

#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/bezier.h"
#include "nn/os/os_Tick.h"
#include "pouch/gsw_event.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/selector.h"
#include "ui/ui.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*マップチェンジ", "D_GamePlay",
};

SceneEntry s_Entry = {"C_Load", C_Load::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

// The animation channel of a slot's arrow.
const s32 ARROW_CHANNEL = 1;
// The animation channel of a slot's selected state.
const s32 SLOT_STATE_CHANNEL = 6;

// The directions in pouch::PouchData::buttonTrigger and stickTrigger.
const u32 BUTTON_LEFT_RIGHT = 0x30;
const u32 BUTTON_UP_DOWN = 0xc0;
const u32 STICK_UP_DOWN = 0x30000;
const u32 STICK_LEFT_RIGHT = 0xc0000;

// The buttons of pouch::PouchData::buttonTrigger the slot window reads.
const u32 BUTTON_DECIDE = 0x100;
const u32 BUTTON_CANCEL = 0x200;
const u32 BUTTON_DELETE = 0x400;
const u32 BUTTON_COPY = 0x800;

// The script the scene runs ("void load::start()").
const char* const LOAD_SCRIPT = "contents:/script/wld/fld/evt/evt_load.bin";

// Where the window keeps the slot layers: its own place, 200 in front.
const f32 LAYER_Z = 200.0f;

// The place of locator `name` of `layer`, or zero when there is none.
inline const nn::util::Vector3f& LocatorPos(ui::Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    return locator != nullptr ? reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos)
                              : nn::util::Vector3f::ConstantZero;
}

// "<prefix><n>", the name of slot n's locator (n counts from 1).
inline std::string SlotLocatorName(const char* prefix, s32 n) {
    std::string name = prefix;
    name += std::to_string(n).c_str();
    return name;
}

// Undoes Layer::refresh(): shows every part and both scissor objects.
inline void ShowParts(ui::Layer& layer) {
    for (const std::unique_ptr<ui::BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags &= ~ui::Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags &= ~ui::Layer::OBJECT_DIRTY;
    }
}

// The animation on channel `channel` of the layer's model, null when the layer has no parts.
inline gfx::ModelAnim* ChannelAnim(ui::Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return nullptr;
    }
    return layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel];
}

// Stops the animation on channel `channel` and puts it at `frame` (how the slots pick the
// frame of an icon's animation).
inline void SetChannelFrame(ui::Layer& layer, s32 channel, f32 frame) {
    gfx::ModelAnim* anim = ChannelAnim(layer, channel);
    if (anim != nullptr) {
        anim->m_Speed = 0.0f;
    }
    anim = ChannelAnim(layer, channel);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(frame);
    }
}

// Whether the animation on channel 0 of `layer` has ended (or there is none).
inline bool IsAnimEnd(ui::Layer& layer) {
    gfx::ModelAnim* anim = ChannelAnim(layer, 0);
    return anim == nullptr || anim->isEnd();
}

// Whether the script context of `thread` still runs.
inline bool IsRunning(const ScriptThread& thread) {
    as::Context* context = as::ContextHandle::Find(thread.index, thread.serial);
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

// The save thread has nothing left to do.
inline bool IsSaveIdle() {
    return save::g_Manager->m_Storage->m_Tasks->isIdle();
}

// Reads slot `slot`'s file on the save thread (save::data::Pouch::readTask).
inline void ReadSlot(s32 slot) {
    save::data::Pouch* pouch = save::g_Manager->m_Pouch;
    pouch->m_IsMissing = false;
    if (slot != save::data::Pouch::SLOT_CURRENT) {
        pouch->m_Slot = slot;
    }
    save::g_Manager->m_Paths->setPath(nullptr);
    save::g_Manager->m_Storage->post(std::bind(&save::data::Pouch::readTask, pouch), false);
}

// The "root" node and the renderer's "fldScene2d" scene, which the layers go under.
inline ui::SceneNode* FindRootNode() {
    ui::SceneNode* root = ui::g_SceneNodes->m_First;
    while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
        root = root->m_Next;
    }
    return root;
}
inline gfx::SceneObj* FindScene2d() {
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    for (std::vector<gfx::Renderer::Entry>::iterator it = scenes.begin(); it != scenes.end(); ++it) {
        if (std::strcmp(it->m_Name, "fldScene2d") == 0) {
            return it->m_Obj != nullptr ? dynamic_cast<gfx::SceneObj*>(it->m_Obj.get()) : nullptr;
        }
    }
    return nullptr;
}

}  // namespace

// 0x7100a21ce8
Scene* C_Load::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<C_Load>(name, 0x32, manager);
}

C_Load::C_Load(Manager* manager)
    : Scene(manager), m_Cursor(0), m_LoadStep(LOAD_STEP_CREATE), m_Thread(), m_Timer(0.0f), m_TimerStep(0.0f),
      m_Mode(0), m_NextMode(0), m_Target(0), m_StartCursor(0), m_WindowText(), m_Selector(nullptr) {
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        m_SlotOutPos[i] = math::Vec3Static::Zero();
        m_SlotInPos[i] = math::Vec3Static::Zero();
    }
    // TODO: the handle at 0x21d10 starts empty (vtable 0x7100f0e100, index 0x4000, group 5).
    save::g_Manager->m_Pouch->initSlot();
}

// 0x7100a1aea4
C_Load::~C_Load() {
    // TODO: releases the object of the handle at 0x21d10 (unlinks it and calls its slot 1).
    if (m_Selector != nullptr) {
        if (m_Selector->IsLinked()) {
            m_Selector->Unlink();
        }
        delete m_Selector;
        m_Selector = nullptr;
    }
    m_CursorLayer.finalize();
    m_KeyGuideLayer.finalize();
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        m_SlotLayers[i].finalize();
    }
    m_BaseLayer.finalize();
    // TODO: drops one reference of LOAD_SCRIPT in the current category of the resource manager
    // (its list at +0x8 + category * 0x10), freeing it to the pool at +0xf0 when none are left.
    // TODO: deletes every entry of the list at +0x40 of the object at 0x7100f0c3b0.
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
}

void C_Load::CreateSaveSlot() {
    // FAKE: shift lambda numbering so the m_OnLoaded lambdas match $_1..$_4.
    ui::SceneNode* root = []() -> ui::SceneNode* { return FindRootNode(); }();
    gfx::SceneObj* scene = FindScene2d();

    ui::Layer* base = &m_BaseLayer;
    base->setup("SaveSlot_Layout", root, scene, false);
    // 0x7100a225d4
    base->m_OnLoaded = [base] {
        for (s32 i = 1; i <= SAVE_SLOT_COUNT; i++) {
            std::string out = "Lct_Out_";
            out += std::to_string(i).c_str();
            std::string in = "Lct_In_";
            in += std::to_string(i).c_str();
            base->findLocator(out.c_str());
            base->findLocator(in.c_str());
        }
        base->findLocator("Lct_Original");
        base->findLocator("Lct_Copy");
        base->findLocator("Lct_Decide");
        base->findLocator("Lct_Delete");
        base->playAnim("SaveSlot_Layout_Wdw_Outend", 0, false, false, false);
        base->refresh();
        if (base->m_Model != nullptr) {
            base->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, LAYER_Z)._v;
        }
    };

    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        ui::Layer* slot = &m_SlotLayers[i];
        slot->setup("SaveSlot", root, scene, false);
        // 0x7100a22968
        slot->m_OnLoaded = [slot] {
            slot->findLocator("Lct_C_");
            slot->playAnim("SaveSlot_State_Default", SLOT_STATE_CHANNEL, false, false, false);
            slot->refresh();
        };
    }

    ui::Layer* cursor = &m_CursorLayer;
    cursor->setup("Cursor_Finger", root, scene, false);
    // 0x7100a22ae8
    cursor->m_OnLoaded = [cursor] {
        cursor->playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        cursor->refresh();
    };

    ui::Layer* keyGuide = &m_KeyGuideLayer;
    keyGuide->setup("Info_System_Key", root, scene, false);
    // 0x7100a22c5c
    keyGuide->m_OnLoaded = [keyGuide] {
        keyGuide->playAnim("Info_System_Key_Off", 0, false, false, false);
        keyGuide->playAnim("Info_System_Key_TypeL", 1, false, false, false);
        keyGuide->setText("Txt_Key_L", "SaveSlot_Keyassign_1");
        keyGuide->setText("Txt_Key_M", "SaveSlot_Keyassign_2");
        ShowParts(*keyGuide);
        if (keyGuide->m_Model != nullptr) {
            keyGuide->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, LAYER_Z)._v;
        }
    };
}

// 0x7100a1b304
bool C_Load::exec() {
    switch (m_LoadStep) {
    case LOAD_STEP_CREATE: {
        g_Wld->startGame();
        wld::res::g_ResManager->m_Category = RES_CATEGORY_SCENE;
        bool flag1 = false;
        bool flag2 = true;
        wld::res::g_ResManager->load<wld::res::ResScript>(LOAD_SCRIPT, flag1, flag2);
        CreateSaveSlot();
        m_LoadStep = LOAD_STEP_WAIT_LAYERS;
        // fallthrough
    }
    case LOAD_STEP_WAIT_LAYERS: {
        if (!wld::res::g_ResManager->isLoaded() || m_BaseLayer.m_Parts.empty() ||
            m_SlotLayers[0].m_Parts.empty() || m_SlotLayers[1].m_Parts.empty() ||
            m_SlotLayers[2].m_Parts.empty() || m_SlotLayers[3].m_Parts.empty() ||
            m_CursorLayer.m_Parts.empty() || m_KeyGuideLayer.m_Parts.empty()) {
            break;
        }
        m_BaseLayer.show();
        as::ContextHandle context =
            as::g_Manager->createNamedContext("load", as::ScriptHandle(), "void load::start()", 0, 0x8000, 2);
        m_Thread.serial = context.m_Serial;
        m_Thread.index = context.m_Index;
        m_Thread.object = context.get();
        m_LoadStep = LOAD_STEP_WAIT_SCRIPT;
        // fallthrough
    }
    case LOAD_STEP_WAIT_SCRIPT:
        if (IsRunning(m_Thread)) {
            break;
        }
        m_LoadStep = LOAD_STEP_WAIT_MSG;
        // fallthrough
    case LOAD_STEP_WAIT_MSG:
        if (!IsSaveIdle()) {
            break;
        }
        m_Cursor = 0;
        m_LoadStep = LOAD_STEP_READ_SLOT;
        ReadSlot(0);
        m_LoadStep = LOAD_STEP_WAIT_SLOT;
        break;
    case LOAD_STEP_READ_SLOT:
        ReadSlot(m_Cursor);
        m_LoadStep = LOAD_STEP_WAIT_SLOT;
        break;
    case LOAD_STEP_WAIT_SLOT: {
        if (!IsSaveIdle()) {
            break;
        }
        save::data::Pouch* pouch = save::g_Manager->m_Pouch;
        bool hasData;
        if (!pouch->m_IsMissing) {
            if (m_Cursor == save::data::Pouch::SLOT_TEMP) {
                // TODO: 0x71009fa634, the revert of the temporary slot.
                pouch->revert();
            } else {
                pouch->revert();
            }
            m_Pouches[m_Cursor] = *pouch::g_PouchData;
            hasData = true;
        } else {
            m_Pouches[m_Cursor].initWork();
            hasData = false;
        }
        m_SlotHasData[m_Cursor] = hasData;
        s32 read = m_Cursor++;
        if (read < SAVE_SLOT_COUNT - 1) {
            m_LoadStep = LOAD_STEP_READ_SLOT;
        } else {
            m_LoadStep = LOAD_STEP_OPENED;
            if (m_Mode == 0) {
                openWindow();
            } else {
                m_Cursor = m_StartCursor;
                for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
                    setupSlot(i, i);
                }
            }
        }
        break;
    }
    case LOAD_STEP_OPENED:
        m_LoadStep = LOAD_STEP_SELECT;
        break;
    case LOAD_STEP_SELECT: {
        // The window's text changes once its out animation has ended.
        if (m_SubStep == 3) {
            if (IsAnimEnd(m_BaseLayer)) {
                m_SubStep = 4;
            }
        } else if (m_SubStep == 2) {
            if (IsAnimEnd(m_BaseLayer)) {
                m_SubStep = 0;
                m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_In", 0, false, false, false);
                if (m_WindowText == "SaveSlot_Wdw_Decide_Play") {
                    m_BaseLayer.setText("Txt_Wdw", m_WindowText.c_str(), m_Cursor + 1, 0, 0, 0, 0);
                } else {
                    m_BaseLayer.setText("Txt_Wdw", m_WindowText.c_str());
                }
                openKeyGuide(true);
            }
        } else if (m_SubStep == 0 && IsAnimEnd(m_BaseLayer)) {
            m_SubStep = 1;
        }
        switch (m_Mode) {
        case 1: {
            // The slots move from their start places to their targets.
            m_Timer += pouch::g_PouchData->fieldTimeStep * m_TimerStep;
            math::bezier::EasingParam ease(math::bezier::CurveType_Circular, math::bezier::EaseType_EaseOut);
            f32 t = math::bezier::Evaluate<f32>(m_Timer, 1.0f, ease);
            for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
                if (m_SlotLayers[i].m_Model != nullptr) {
                    const math::Vec3& from = m_SlotOutPos[i];
                    const math::Vec3& to = m_SlotInPos[i];
                    m_SlotLayers[i].m_Model->m_Translate =
                        math::Vec3(from.get_x() + t * (to.get_x() - from.get_x()), from.get_y() + t * (to.get_y() - from.get_y()),
                                   from.get_z() + t * (to.get_z() - from.get_z()))._v;
                }
            }
            if (m_Timer >= 1.0f) {
                m_Timer = 1.0f;
                for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
                    m_SlotOutPos[i] = m_SlotInPos[i];
                    if (m_SlotLayers[i].m_Model != nullptr) {
                        m_SlotLayers[i].m_Model->m_Translate = m_SlotOutPos[i]._v;
                    }
                }
                m_Mode = m_NextMode;
                if (m_Mode == MODE_KEY_TYPE_M || m_Mode == MODE_KEY_TYPE_L) {
                    m_CursorLayer.show();
                    const nn::util::Vector3f& pos = LocatorPos(m_SlotLayers[m_Cursor], "Lct_C_");
                    if (m_CursorLayer.m_Model != nullptr) {
                        m_CursorLayer.m_Model->m_Translate = pos._v;
                    }
                    if (m_Mode == MODE_KEY_TYPE_M) {
                        playArrowAnim(false);
                    }
                    openKeyGuide(false);
                }
            }
            break;
        }
        case MODE_KEY_TYPE_L: {
            // Picking the slot to play, copy or delete.
            if ((m_SubStep > 3 || m_SubStep == 1) && !moveCursor()) {
                u32 trigger = pouch::g_PouchData->buttonTrigger;
                const char* se;
                if ((trigger & BUTTON_DECIDE) != 0) {
                    changeMode(3);
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDecide", SLOT_STATE_CHANNEL, false,
                                                    false, false);
                    m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                    se = "SE_SYS_Title_SaveMenu_Decide";
                } else if ((trigger & BUTTON_COPY) != 0) {
                    if (!m_SlotHasData[m_Cursor]) {
                        m_SlotLayers[m_Cursor].playAnim("SaveSlot_Push_Disable", 7, true, false, false);
                        se = "SE_SYS_Title_SaveMenu_CopySlot_NG";
                    } else {
                        // Copy: the cursor moves on to the first other slot, an empty one first.
                        m_Target = m_Cursor;
                        m_Mode = MODE_KEY_TYPE_M;
                        // TODO: the exact search order of 0x7100a1e4c8 (the next empty slot
                        // after the target, else the other slots).
                        s32 next = m_Target == 0 ? 1 : 0;
                        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
                            if (i != m_Target && !m_SlotHasData[i]) {
                                next = i;
                                break;
                            }
                        }
                        m_Cursor = next;
                        m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DefaultToSelect", SLOT_STATE_CHANNEL,
                                                        false, false, false);
                        const nn::util::Vector3f& pos = LocatorPos(m_SlotLayers[m_Cursor], "Lct_C_");
                        if (m_CursorLayer.m_Model != nullptr) {
                            m_CursorLayer.m_Model->m_Translate = pos._v;
                        }
                        playArrowAnim(false);
                        m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                        se = "SE_SYS_Title_SaveMenu_CopySlot_Decide";
                    }
                } else if ((trigger & BUTTON_DELETE) != 0) {
                    if (m_SlotHasData[m_Cursor]) {
                        changeMode(13);
                        m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDecide", SLOT_STATE_CHANNEL,
                                                        false, false, false);
                        m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                        se = "SE_SYS_Title_SaveMenu_Decide";
                    } else {
                        m_SlotLayers[m_Cursor].playAnim("SaveSlot_Push_Disable", 7, true, false, false);
                        se = "SE_SYS_Title_SaveMenu_NG";
                    }
                } else if ((trigger & BUTTON_CANCEL) != 0) {
                    changeMode(24);
                    m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_Out", 0, false, false, false);
                    m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                    se = "SE_SYS_Title_SaveMenu_Back";
                } else {
                    break;
                }
                snd::se::Play("", se, snd::Fade(0.0f), 0.0f, 1.0f);
            }
            break;
        }
        case 3:
            m_Mode = 4;
            break;
        case 4:
            // TODO: opens a ui::hud::Selector (0xbb0 bytes, 0x710097bb50) on the HUD manager's
            // list with "SaveSlot_Select_Start" (0x710097f79c), placed at (0, -250, 200), its
            // cursor on the last row, both texts cleared and its flags 0x6f0-0x6f4 set; its
            // state at 0x72c becomes 2.
            m_Mode = 5;
            break;
        case 5:
            if (m_Selector->m_State == 4) {
                if (m_Selector->getChoice() == 0) {
                    // TODO: mode 6 (start the game from the slot), 0x7100a1d8d0.
                    m_Mode = 6;
                } else {
                    changeMode(MODE_KEY_TYPE_L);
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DecideToSelect", SLOT_STATE_CHANNEL, false,
                                                    false, false);
                }
                m_Selector->close();
                m_Selector = nullptr;
            }
            break;
        case 6:
            m_LoadStep = LOAD_STEP_END;
            break;
        case MODE_KEY_TYPE_M:
            // Picking the slot to copy to.
            if ((m_SubStep > 3 || m_SubStep == 1) && !moveCursor()) {
                u32 trigger = pouch::g_PouchData->buttonTrigger;
                if ((trigger & BUTTON_DECIDE) != 0) {
                    changeMode(8);
                    playArrowAnim(true);
                    m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                    snd::se::Play("", "SE_SYS_Title_SaveMenu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                } else if ((trigger & BUTTON_CANCEL) != 0) {
                    m_Mode = MODE_KEY_TYPE_L;
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false,
                                                    false, false);
                    m_Cursor = m_Target;
                    // TODO: the rest of the cancel (0x7100a1e5xx): the cursor back on the
                    // target, its arrow off and the key guide.
                }
            }
            break;
        default:
            // TODO: modes 8-24: the copy and delete questions and their save thread work
            // ("SaveSlot_Select_Delete", SE_SYS_Title_SaveMenu_CopySlot_Finish,
            // SE_SYS_Title_SaveMenu_Delete), and the window texts set by m_SubStep
            // ("SaveSlot_Wdw_Select_Play", "_Decide_Play", "_Select_Copy", "_Decide_Copy",
            // "_Decide_Copy_ToNull", "_Copied", "_Decide_Delete", "_Deleted").
            break;
        }
        break;
    }
    case LOAD_STEP_END:
        // TODO: steps 8-20: the window leaves ("SaveSlot_Layout_All_Out", SND_FADE_VERY_SLOW,
        // SE_SYS_Title_SaveMenu_Up) with the slot layers attached to its Lct_Decide, a second
        // "load" thread runs, and the next scene is chosen: D_GamePlay with mapId "aaa_00" and
        // linkId "prologue_from_the_start", or "dmo_00" / "demo_op_short", or the saved map.
        // Steps 19 and 20 set the manager's label at +0x88 (0x7100c9c6e0, 0x7100c54b5a), its
        // flag at +0x60, and return false.
        break;
    default:
        break;
    }
    m_BaseLayer.update();
    m_CursorLayer.update();
    m_KeyGuideLayer.update();
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        if (!m_SlotLayers[i].m_IsAttached) {
            m_SlotLayers[i].update();
        }
    }
    return true;
}

void C_Load::playArrowAnim(bool off) {
    if (m_Cursor < 0) {
        return;
    }
    if (off) {
        if (m_Target < 0) {
            m_SlotLayers[m_Cursor].playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
        } else {
            m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
        }
        return;
    }
    // The slots are two rows of two: the same row, the same column or diagonal.
    if (m_Target / 2 == m_Cursor / 2) {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Side", ARROW_CHANNEL, false, false, false);
    } else if (m_Target % 2 == m_Cursor % 2) {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_UnderTop", ARROW_CHANNEL, false, false, false);
    } else {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Diagonal", ARROW_CHANNEL, false, false, false);
    }
}

void C_Load::openKeyGuide(bool sound) {
    if (m_Mode == MODE_KEY_TYPE_M) {
        m_KeyGuideLayer.playAnim("Info_System_Key_TypeM", 1, false, false, false);
        m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    } else if (m_Mode == MODE_KEY_TYPE_L) {
        m_KeyGuideLayer.playAnim("Info_System_Key_TypeL", 1, false, false, false);
        m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    }
    if (sound) {
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Info", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

// 0x7100a207ec
bool C_Load::moveCursor() {
    s32 prev = m_Cursor;
    if ((pouch::g_PouchData->buttonTrigger & BUTTON_LEFT_RIGHT) != 0 ||
        (pouch::g_PouchData->stickTrigger & STICK_LEFT_RIGHT) != 0) {
        // The other slot of the row.
        m_Cursor = m_Cursor / 2 * 2 + (m_Cursor + 1) % 2;
    } else if ((pouch::g_PouchData->buttonTrigger & BUTTON_UP_DOWN) != 0 ||
               (pouch::g_PouchData->stickTrigger & STICK_UP_DOWN) != 0) {
        // The other slot of the column.
        m_Cursor = m_Cursor % 2 + (m_Cursor / 2 + 1) % 2 * 2;
    }
    if (m_Mode == MODE_KEY_TYPE_M) {
        // The slot being copied cannot be picked.
        if (m_Cursor == m_Target) {
            m_Cursor = prev;
        }
        if (m_Cursor != prev) {
            playArrowAnim(false);
        }
    }
    s32 cur = m_Cursor;
    if (cur != prev) {
        m_SlotLayers[prev].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false, false, false);
        m_SlotLayers[cur].playAnim("SaveSlot_State_DefaultToSelect", SLOT_STATE_CHANNEL, false, false, false);
        gfx::lct::Locator* locator = m_SlotLayers[cur].findLocator("Lct_C_");
        if (m_CursorLayer.m_Model != nullptr) {
            const nn::util::Vector3f& pos = locator != nullptr
                                                ? reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos)
                                                : nn::util::Vector3f::ConstantZero;
            reinterpret_cast<nn::util::Vector3f&>(m_CursorLayer.m_Model->m_Translate) = pos;
        }
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return prev != cur;
}

// 0x7100a1e6c0
void C_Load::openWindow() {
    m_Cursor = pouch::g_PouchData->saveSlot;
    snd::se::Play("", "SE_SYS_Title_SaveMenu_In", snd::Fade(0.0f), 0.0f, 1.0f);
    m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_In", 0, false, false, false);
    m_SubStep = 0;
    m_BaseLayer.setText("Txt_Wdw", "SaveSlot_Wdw_Select_Play");
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        std::string out = "Lct_Out_";
        out += std::to_string(i + 1).c_str();
        std::string in = "Lct_In_";
        in += std::to_string(i + 1).c_str();
        gfx::lct::Locator* outLct = m_BaseLayer.findLocator(out.c_str());
        m_SlotOutPos[i] = outLct != nullptr
                              ? reinterpret_cast<const nn::util::Vector3f&>(outLct->m_WorldPos)
                              : nn::util::Vector3f::ConstantZero;
        gfx::lct::Locator* inLct = m_BaseLayer.findLocator(in.c_str());
        m_SlotInPos[i] = inLct != nullptr
                             ? reinterpret_cast<const nn::util::Vector3f&>(inLct->m_WorldPos)
                             : nn::util::Vector3f::ConstantZero;
        m_SlotLayers[i].show();
        if (m_SlotLayers[i].m_Model != nullptr) {
            reinterpret_cast<nn::util::Vector3f&>(m_SlotLayers[i].m_Model->m_Translate) = m_SlotOutPos[i];
        }
        setupSlot(i, i);
    }
    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_Select", SLOT_STATE_CHANNEL, false, false, false);
    snd::se::Play("", "SE_SYS_Title_SaveMenu_Info", snd::Fade(0.0f), 0.0f, 1.0f);
    m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    m_Mode = 1;
    m_NextMode = 2;
    m_Timer = 0.0f;
    m_TimerStep = 0.05f;
    m_Target = -1;
}

// 0x7100a1eb4c
void C_Load::setupSlot(s32 slot, s32 pouchIndex) {
    pouch::PouchData data = m_Pouches[pouchIndex];
    ui::Layer& layer = m_SlotLayers[slot];
    bool hasData = m_SlotHasData[pouchIndex];

    std::string type = SlotLocatorName("SaveSlot_Type_", slot + 1);
    layer.playAnim(type.c_str(), 0, false, false, false);
    layer.playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
    layer.setText("Txt_SlotTitle", "SaveSlot_SlotTitle", slot + 1, 0, 0, 0, 0);

    if (!hasData) {
        layer.playAnim("SaveSlot_IconParty_Off", 3, false, false, false);
        layer.playAnim("SaveSlot_Info_Null", 4, false, false, false);
        layer.playAnim("SaveSlot_StarStone_Open", 5, false, false, false);
        SetChannelFrame(layer, 5, 0.0f);
        return;
    }

    // Mario's icon: frames 0-8 by the emblems equipped (L, W, both) and whether a gold emblem
    // is; 4 is Shadow Mario.
    layer.playAnim("SaveSlot_IconMAR_Type", 2, false, false, false);
    s32 gold = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
            gold++;
        }
    }
    s32 marioFrame;
    if (data.kagemarioMode) {
        marioFrame = 4;
    } else if (data.isLWEmblemEquipped()) {
        marioFrame = gold > 0 ? 8 : 3;
    } else {
        s32 l = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_L") {
                l++;
            }
        }
        if (l > 0) {
            marioFrame = gold > 0 ? 6 : 1;
        } else {
            s32 w = 0;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_W") {
                    w++;
                }
            }
            if (w > 0) {
                marioFrame = gold > 0 ? 7 : 2;
            } else {
                marioFrame = gold > 0 ? 5 : 0;
            }
        }
    }
    SetChannelFrame(layer, 2, static_cast<f32>(marioFrame));

    // The partner following Mario; the Yoshi's frame is by its colour.
    s32 party = data.followingParty;
    if (party == 0) {
        layer.playAnim("SaveSlot_IconParty_Off", 3, false, false, false);
    } else {
        layer.playAnim("SaveSlot_IconParty_Type", 3, false, false, false);
        switch (party) {
        case 1:
            SetChannelFrame(layer, 3, 0.0f);
            break;
        case 2:
            SetChannelFrame(layer, 3, 1.0f);
            break;
        case 3:
            SetChannelFrame(layer, 3, 2.0f);
            break;
        case pouch::PARTY_YOSHI: {
            static const f32 YOSHI_FRAMES[] = {3.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f};
            u8 color = data.party[pouch::PARTY_YOSHI].color;
            if (color < 7) {
                layer.setAnimFrame(3, YOSHI_FRAMES[color]);
            }
            break;
        }
        case 5:
            SetChannelFrame(layer, 3, 4.0f);
            break;
        case 6:
            SetChannelFrame(layer, 3, 5.0f);
            break;
        case 7:
            SetChannelFrame(layer, 3, 6.0f);
            break;
        }
    }

    // Cleared once the story reached STG9_01. FIXME: main inlines the event table search.
    const char* info = pouch::GetGswEventNo(data.gswEvent, 0) >= pouch::GetGswEventNo("STG9_01", 0)
                           ? "SaveSlot_Info_Clear"
                           : "SaveSlot_Info_NoClear";
    layer.playAnim(info, 4, false, false, false);

    // The crystal stars held.
    layer.playAnim("SaveSlot_StarStone_Open", 5, false, false, false);
    std::vector<std::string> stars;
    stars.push_back(std::string("ITEM_KEY_DIAMOND_STAR"));
    stars.push_back(std::string("ITEM_KEY_EMERALDSTAR"));
    stars.push_back(std::string("ITEM_KEY_GOLD_STAR"));
    stars.push_back(std::string("ITEM_KEY_RUBYSTAR"));
    stars.push_back(std::string("ITEM_KEY_SAPPHIRESTAR"));
    stars.push_back(std::string("ITEM_KEY_GARNETSTAR"));
    stars.push_back(std::string("ITEM_KEY_CRYSTAL_STAR"));
    f32 starCount = 0.0f;
    for (size_t i = 0; i < stars.size(); i++) {
        if (data.checkItem(stars[i].c_str()) != 0) {
            starCount += 1.0f;
        }
    }
    SetChannelFrame(layer, 5, starCount);

    layer.setText("Txt_Level_Num", "SaveSlot_Level_Num", data.level, 0, 0, 0, 0);
    nn::os::Tick playTime = {data.playTime};
    u32 seconds = static_cast<u32>(nn::os::ConvertToTimeSpan(playTime).m_NanoSeconds / 1000000000);
    s32 hours = seconds < 36000000 ? seconds / 3600 : 9999;
    s32 minutes = seconds < 36000000 ? seconds % 3600 / 60 : 59;
    layer.setText("Txt_Playtime_Num", "SaveSlot_Playtime_Num", hours, minutes, 0, 0, 0);
    layer.setText("Txt_Lastplay_Num", "SaveSlot_Lastplay_Num", data.year, data.month, data.day, data.hour,
                  data.minute);
}

// 0x7100a20a78
void C_Load::changeMode(s32 mode) {
    m_Mode = 1;
    m_NextMode = mode;
    m_Timer = 0.0f;
    m_CursorLayer.refresh();
    switch (m_NextMode) {
    case MODE_KEY_TYPE_L:
    case MODE_KEY_TYPE_M:
        // Back into the window.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            std::string in = SlotLocatorName("Lct_In_", i + 1);
            m_SlotInPos[i] = LocatorPos(m_BaseLayer, in.c_str());
        }
        break;
    case 3:
    case 13:
        // The slot picked to play (3) or delete (13) goes to the middle, the others out.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (i == m_Cursor) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, m_NextMode == 3 ? "Lct_Decide" : "Lct_Delete");
            } else {
                std::string out = SlotLocatorName("Lct_Out_", i + 1);
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
            }
        }
        break;
    case 8:
        // Copying: the slot copied to and the slot copied from.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (i == m_Cursor) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Copy");
            } else if (i == m_Target) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Original");
            } else {
                std::string out = SlotLocatorName("Lct_Out_", i + 1);
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
            }
        }
        break;
    case 24:
        // The window closes: every slot out.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            std::string out = SlotLocatorName("Lct_Out_", i + 1);
            m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
        }
        break;
    default:
        break;
    }
    // The slots keep their depth from the start.
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        m_SlotOutPos[i].set_z(m_SlotInPos[i].get_z());
    }
}

}  // namespace scenes
}  // namespace scene
