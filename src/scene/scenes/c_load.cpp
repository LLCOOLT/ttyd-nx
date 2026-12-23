#include "scene/scenes/c_load.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "fade/fade.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/bezier.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/os/os_Tick.h"
#include "pouch/gsw_event.h"
#include "save/data/config.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "scene/manager.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/fld/npc/npc.h"
#include "wld/gfx_obj.h"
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

/** The place of locator `name` of `layer`, or zero when there is none. */
inline const nn::util::Vector3f& LocatorPos(ui::Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    return locator != nullptr ? locator->m_WorldPos
                              : nn::util::Vector3f::ConstantZero;
}

/** Undoes Layer::hide(): shows every part and both scissor objects. */
inline void ShowParts(ui::Layer& layer) {
    for (const std::unique_ptr<ui::BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** The animation on channel `channel` of the layer's model, null when the layer has no parts. */
inline gfx::ModelAnim* ChannelAnim(ui::Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return nullptr;
    }
    return layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
}

/**
 * Stops the animation on channel `channel` and puts it at `frame` (how the slots pick the
 * frame of an icon's animation).
 */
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

/** Whether the animation on channel 0 of `layer` has ended (or there is none). */
inline bool IsAnimEnd(ui::Layer& layer) {
    gfx::ModelAnim* anim = ChannelAnim(layer, 0);
    return anim == nullptr || anim->isEnd();
}

/** Whether the script context of `thread` still runs. */
inline bool IsRunning(const ScriptThread& thread) {
    // ScriptThread has an as::ContextHandle's layout.
    as::Context* context = reinterpret_cast<const as::ContextHandle&>(thread).get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** The save thread has nothing left to do. */
inline bool IsSaveIdle() {
    return save::g_Manager->m_Storage->m_Tasks->isIdle();
}

/** The "root" node, which the layers go under. */
inline ui::SceneNode* FindRootNode() {
    ui::SceneNode* root = ui::g_SceneNodes->m_First;
    while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
        root = root->m_Next;
    }
    return root;
}

/** Whether `str` is `text`. */
inline bool IsText(const std::string& str, const char* text) {
    size_t length = std::char_traits<char>::length(text);
    return length == str.size() && str.compare(0, std::string::npos, text, length) == 0;
}

/** Starts `decl` of the "load" script on a thread of its own. */
// FAKE: always_inline (here and on PutCursor, OpenSelector and CancelDelete): main
// inlines them at every call, but most of their calls sit where the inliner counts them cold
// (behind several tests in a case of a large switch: threshold 45) or they cost more than 325, so
// they stay calls.
__attribute__((always_inline)) inline void RunThread(ScriptThread& thread, const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext("load", as::ScriptHandle(), decl, 0, 0x8000, 2);
    thread.serial = context.m_Serial;
    thread.index = context.m_Index;
    thread.object = context.get();
}

/**
 * Makes `slot` the pouch's slot and the one it writes, unless it is the temporary or the current
 * one.
 */
inline void SetSlot(save::data::Pouch* pouch, s32 slot) {
    if (slot != save::data::Pouch::SLOT_TEMP && slot != save::data::Pouch::SLOT_CURRENT) {
        pouch->m_Slot = slot;
        pouch->m_WriteSlot = slot;
    }
}

/** Puts the cursor on slot `slot`'s "Lct_C_". */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void PutCursor(C_Load& self, s32 slot) {
    const nn::util::Vector3f& pos = LocatorPos(self.m_SlotLayers[slot], "Lct_C_");
    if (self.m_CursorLayer.m_Model != nullptr) {
        reinterpret_cast<nn::util::Vector3f&>(self.m_CursorLayer.m_Model->m_Translate) = pos;
    }
}

/**
 * Opens the yes/no question `label` at `pos` with the cursor on row `row`; the "play" question
 * has a decide sound of its own.
 */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void OpenSelector(C_Load& self, const char* label, const math::Vec3& pos, s32 row, bool start) {
    ui::hud::Manager* hud = ui::g_Manager;
    ui::hud::Selector* selector = new ui::hud::Selector(hud);
    hud->m_Items.push_back(*selector);
    self.m_Selector = selector;
    selector->setup(label, nullptr, 0xffffffff);
    ui::hud::Selector* s = self.m_Selector;
    s->m_CellPos = pos;
    for (ui::hud::Selector::Cell* cell : s->m_Cells) {
        const math::Vec3& p = s->m_CellPos;
        cell->m_Pos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
    }
    // The choice the cursor tag names: the second.
    const s32 defaultChoice = 1;
    ui::hud::Selector* tagged = self.m_Selector;
    tagged->m_NoDefault = defaultChoice >= 0;
    s32 choice = -1;
    for (s32 i = 0; i <= defaultChoice; i++) {
        if ((tagged->m_Choices >> i) & 1) {
            choice++;
        }
    }
    tagged->m_DefaultChoice = choice;
    if (!self.m_Selector->m_Cells.empty()) {
        s32 count = static_cast<s32>(self.m_Selector->m_Cells.size());
        self.m_Selector->m_CursorRow = row < count ? row : count - 1;
    }
    if (start) {
        self.m_Selector->m_DecideSE.assign("SE_SYS_Title_SaveMenu_Decide_Start");
    }
    self.m_Selector->m_CancelSE.assign("SE_SYS_Title_SaveMenu_Cancel");
    ui::hud::Selector* opened = self.m_Selector;
    opened->m_CellsActive = true;
    opened->m_StateActive = true;
    opened->m_Decided = true;
    opened->m_Answered = false;
    opened->m_DecideWait = 2;
    opened->m_AnswerWait = 0;
    opened->m_SkipOpenAnim = false;
}

/** Opens a message window with `param` in front of the slots. */
inline void OpenMessage(C_Load& self, const msg::MessageParam& param) {
    msg::Manager* manager = msg::g_Manager;
    msg::Message* message = new msg::Message(manager, param);
    manager->m_Messages.push_back(*message);
    // FAKE: msg::Handle's operator= is out of line (src/script/msg.cpp); main copies the members.
    static_cast<util::HandleBase&>(self.m_Message) = msg::Handle<msg::Message>(message);
    self.m_Message->m_Pos.set_z(LAYER_Z);
    self.m_Message->m_OpenRequest = true;
}

/** The same for the delete question. */
// FAKE: a copy of OpenMessage that builds the handle empty and links it, always inlined (so before
// OpenMessage's call): main allocates the handle's values in other registers at the two calls and does not
// share their code.
__attribute__((always_inline)) inline void OpenDeleteMessage(C_Load& self, const msg::MessageParam& param) {
    msg::Manager* manager = msg::g_Manager;
    msg::Message* message = new msg::Message(manager, param);
    manager->m_Messages.push_back(*message);
    msg::Handle<msg::Message> handle;
    handle.link(message);
    static_cast<util::HandleBase&>(self.m_Message) = handle;
    self.m_Message->m_Pos.set_z(LAYER_Z);
    self.m_Message->m_OpenRequest = true;
}

/** The description of a message, everything but the flag empty. */
// FAKE: the unit handle's object is cleared once more, after its vtable's store: main schedules
// MODE_COPY_ASK's stores as in that order. A function of its own, so that the clears of the first values are
// gone before the link and the parameter's memsets stay in their order.
inline msg::MessageParam MakeMessageParam() {
    msg::MessageParam param = {};
    param.unit.m_Object = nullptr;
    param.clipScroll = true;
    return param;
}

/** Closes the message window. */
// FAKE: the handle is looked up here instead of with get(), and m_OpenRequest is stored through a
// byte pointer: main reaches the three flags from the window's address, each with an offset of its
// own (with plain members CodeGenPrepare rebases them on m_OpenRequest's address).
inline void CloseMessage(const msg::Handle<msg::Message>& handle) {
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    util::HandlePtr* object = slot.object;
    object = slot.serial == handle.m_Serial ? object : nullptr;
    msg::Message* message = reinterpret_cast<msg::Message*>(object);
    reinterpret_cast<u8*>(object)[offsetof(msg::Message, m_OpenRequest)] = false;
    if (message->m_State >= msg::Message::STATE_READY) {
        message->m_State = msg::Message::STATE_CLOSE;
    } else {
        message->m_CloseRequest = true;
    }
    message->m_StopOnFinish = true;
}

/** The delete was cancelled: the slots go back into the window. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void CancelDelete(C_Load& self) {
    self.changeMode(C_Load::MODE_SELECT);
    self.m_SlotLayers[self.m_Cursor].playAnim("SaveSlot_State_DecideToSelect", SLOT_STATE_CHANNEL, false, false,
                                              false);
    CloseMessage(self.m_Message);
    self.m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
}

/** Puts the slots on their targets, where the next move starts. */
inline void PutSlots(C_Load& self) {
    for (s32 i = 0; i < C_Load::SAVE_SLOT_COUNT; i++) {
        self.m_SlotOutPos[i] = self.m_SlotInPos[i];
        if (self.m_SlotLayers[i].m_Model != nullptr) {
            reinterpret_cast<nn::util::Vector3f&>(self.m_SlotLayers[i].m_Model->m_Translate) = self.m_SlotOutPos[i];
        }
    }
}

/**
 * The window's text becomes `text`: shown at once when the window is closed, else after the
 * window has gone out.
 */
inline void SetWindowText(C_Load& self, const std::string& text) {
    self.m_WindowText = text;
    if (self.m_SubStep == 1) {
        self.m_SubStep = 2;
        self.m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_Out", 0, false, false, false);
    } else if (self.m_SubStep == 4) {
        self.m_SubStep = 0;
        self.m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_In", 0, false, false, false);
        self.m_BaseLayer.setText("Txt_Wdw", self.m_WindowText.c_str());
    }
}

}  // namespace

/**
 * The description of a message with the number of slot `cursor` as its first value, no label yet.
 * Not in the unnamed namespace: there the compiler passes `cursor` by value and reads it before the parameter's
 * stores. A function of its own, so that the value's clear does not hold back the caller's loads.
 */
inline msg::MessageParam MakeNumberParam(const s32& cursor) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.values[0] = cursor + 1;
    return param;
}

/** Creates the scene under the scene manager. */
Scene* C_Load::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<C_Load>(name, 0x32, manager);
}

C_Load::C_Load(Manager* manager)
    : Scene(manager, NoStep()), m_LoadStep(LOAD_STEP_CREATE), m_NextStep(0), m_Thread(), m_SlotOutPos(),
      m_SlotInPos(), m_Mode(0), m_NextMode(0), m_Target(0), m_StartCursor(0), m_WindowText(), m_Selector(nullptr) {
    save::g_Manager->m_Pouch->initSlot();
}

C_Load::~C_Load() {
    if (msg::Message* message = m_Message.get()) {
        msg::MessageList& messages = message->m_Manager->m_Messages;
        msg::MessageList::iterator it = messages.iterator_to(*message);
        if (message->IsLinked() & (messages.end() != it)) {
            messages.erase(it);
        }
        delete message;
    }
    if (ui::hud::Selector* selector = m_Selector) {
        if (selector->IsLinked()) {
            selector->m_Manager->m_Items.erase(*selector);
            delete selector;
        }
        m_Selector = nullptr;
    }
    m_CursorLayer.finalize();
    m_KeyGuideLayer.finalize();
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        m_SlotLayers[i].finalize();
    }
    m_BaseLayer.finalize();
    wld::res::g_ResManager->releasePath(LOAD_SCRIPT);
    // The message windows still open are deleted.
    {
        msg::MessageList& messages = msg::g_Manager->m_Messages;
        while (!messages.empty()) {
            msg::Message* message = &messages.back();
            if (message->IsLinked()) {
                messages.erase(*message);
            }
            delete message;
        }
    }
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
}

/** Starts loading the seven layers, each with a callback that sets it up once built. */
void C_Load::CreateSaveSlot() {
    // The layers go under the renderer's "fldScene2d" scene and the "root" node.
    const char* sceneName = "fldScene2d";
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it =
        std::find_if(scenes.begin(), scenes.end(), [sceneName](const gfx::Renderer::Entry& entry) {
            return std::strcmp(entry.m_Name, sceneName) == 0;
        });
    gfx::SceneObj* scene = nullptr;
    if (it != scenes.end() && it->m_Obj != nullptr) {
        scene = dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    ui::SceneNode* root = FindRootNode();

    ui::Layer* base = &m_BaseLayer;
    base->setup("SaveSlot_Layout", root, scene, false);
    base->setOnLoaded([base] {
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
        base->hide();
        if (base->m_Model != nullptr) {
            base->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, LAYER_Z)._v;
        }
    });

    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        ui::Layer* slot = &m_SlotLayers[i];
        slot->setup("SaveSlot", root, scene, false);
        slot->setOnLoaded([slot] {
            slot->findLocator("Lct_C_");
            slot->playAnim("SaveSlot_State_Default", SLOT_STATE_CHANNEL, false, false, false);
            slot->hide();
        });
    }

    ui::Layer* cursor = &m_CursorLayer;
    cursor->setup("Cursor_Finger", root, scene, false);
    cursor->setOnLoaded([cursor] {
        cursor->playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        cursor->hide();
    });

    ui::Layer* keyGuide = &m_KeyGuideLayer;
    keyGuide->setup("Info_System_Key", root, scene, false);
    keyGuide->setOnLoaded([keyGuide] {
        keyGuide->playAnim("Info_System_Key_Off", 0, false, false, false);
        keyGuide->playAnim("Info_System_Key_TypeL", 1, false, false, false);
        keyGuide->setText("Txt_Key_L", "SaveSlot_Keyassign_1");
        keyGuide->setText("Txt_Key_M", "SaveSlot_Keyassign_2");
        ShowParts(*keyGuide);
        if (keyGuide->m_Model != nullptr) {
            keyGuide->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, LAYER_Z)._v;
        }
    });
}

/** The slot window: the window text, then the current mode. */
void C_Load::updateSelect() {
    // The window's text changes once its out animation has ended.
    if (m_SubStep == 0) {
        if (IsAnimEnd(m_BaseLayer)) {
            m_SubStep = 1;
        }
    } else if (m_SubStep == 2) {
        if (IsAnimEnd(m_BaseLayer)) {
            m_SubStep = 0;
            m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_In", 0, false, false, false);
            if (IsText(m_WindowText, "SaveSlot_Wdw_Decide_Play")) {
                m_BaseLayer.setText("Txt_Wdw", m_WindowText.c_str(), m_Cursor + 1, 0, 0, 0, 0);
            } else {
                m_BaseLayer.setText("Txt_Wdw", m_WindowText.c_str());
            }
            openKeyGuide(true);
        }
    } else if (m_SubStep == 3 && IsAnimEnd(m_BaseLayer)) {
        m_SubStep = 4;
    }
    s32 mode = m_Mode;
    switch (mode) {
    case MODE_MOVE: {
        // The slots move from their start places to their targets.
        f32 t = math::bezier::Evaluate<f32>(
            m_Timer += pouch::g_PouchData->fieldTimeStep * m_TimerStep, 1.0f,
            math::bezier::EasingParam(math::bezier::CurveType_Circular, math::bezier::EaseType_EaseOut));
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (m_SlotLayers[i].m_Model != nullptr) {
                const math::Vec3 from = m_SlotOutPos[i];
                m_SlotLayers[i].m_Model->m_Translate = (from + (m_SlotInPos[i] - from) * t)._v;
            }
        }
        if (m_Timer >= 1.0f) {
            m_Timer = 1.0f;
            PutSlots(*this);
            m_Mode = m_NextMode;
            if (m_Mode == MODE_KEY_TYPE_L || m_Mode == MODE_KEY_TYPE_M) {
                m_CursorLayer.show();
                PutCursor(*this, m_Cursor);
                if (m_Mode == MODE_KEY_TYPE_M) {
                    playArrowAnim(false);
                }
                openKeyGuide(false);
            }
        }
        return;
    }
    case MODE_SELECT: {
        // Picking the slot to play, copy or delete.
        // FAKE: the branch weight here and in MODE_COPY_SELECT: main lays the buttons' code out after the
        // window texts, so its cursor test counts as taken less than half the time.
        if ((m_SubStep > 3 || m_SubStep == 1) && __builtin_expect_with_probability(!moveCursor(), true, 0.27)) {
            u32 trigger = pouch::g_PouchData->buttonTrigger;
            if ((trigger & BUTTON_DECIDE) != 0) {
                changeMode(MODE_PLAY_DECIDE);
                m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDecide", SLOT_STATE_CHANNEL, false,
                                                false, false);
                m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Title_SaveMenu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if ((trigger & BUTTON_COPY) != 0) {
                if (!m_SlotHasData[m_Cursor]) {
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_Push_Disable", 7, true, false, false);
                    snd::se::Play("", "SE_SYS_Title_SaveMenu_CopySlot_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    // Copy: the cursor moves on to the first empty other slot, else to the
                    // first other slot.
                    m_Target = m_Cursor;
                    m_Mode = MODE_COPY_SELECT;
                    s32 next;
                    for (next = 0; next < SAVE_SLOT_COUNT; next++) {
                        if (next != m_Target && !m_SlotHasData[next]) {
                            break;
                        }
                    }
                    if (next == SAVE_SLOT_COUNT) {
                        next = m_Target == 0 ? 1 : 0;
                    }
                    m_Cursor = next;
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DefaultToSelect", SLOT_STATE_CHANNEL,
                                                    false, false, false);
                    PutCursor(*this, m_Cursor);
                    playArrowAnim(false);
                    m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                    snd::se::Play("", "SE_SYS_Title_SaveMenu_CopySlot_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((trigger & BUTTON_DELETE) != 0) {
                if (m_SlotHasData[m_Cursor]) {
                    changeMode(MODE_DELETE_DECIDE);
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDecide", SLOT_STATE_CHANNEL,
                                                    false, false, false);
                    m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                    snd::se::Play("", "SE_SYS_Title_SaveMenu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    m_SlotLayers[m_Cursor].playAnim("SaveSlot_Push_Disable", 7, true, false, false);
                    snd::se::Play("", "SE_SYS_Title_SaveMenu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((trigger & BUTTON_CANCEL) != 0) {
                changeMode(MODE_BACK);
                m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_Out", 0, false, false, false);
                m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Title_SaveMenu_Back", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        break;
    }
    case MODE_PLAY_DECIDE:
        m_Mode = MODE_PLAY_ASK;
        break;
    case MODE_PLAY_ASK:
        OpenSelector(*this, "SaveSlot_Select_Start", math::Vec3(0.0f, -250.0f, LAYER_Z), 0, true);
        m_Mode = MODE_PLAY_WAIT;
        break;
    case MODE_PLAY_WAIT:
        if (m_Selector->m_State == 4) {
            if (m_Selector->getChoice() == 0) {
                m_Mode = MODE_PLAY;
            } else {
                changeMode(MODE_SELECT);
                m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DecideToSelect", SLOT_STATE_CHANNEL, false,
                                                false, false);
            }
            m_Selector->close();
            m_Selector = nullptr;
        }
        break;
    case MODE_PLAY:
        m_LoadStep = LOAD_STEP_START;
        break;
    case MODE_COPY_SELECT:
        // Picking the slot to copy to.
        // FAKE: branch weight: it decides the order of the blocks.
        if ((m_SubStep > 3 || m_SubStep == 1) && __builtin_expect_with_probability(!moveCursor(), true, 0.27)) {
            if ((pouch::g_PouchData->buttonTrigger & BUTTON_DECIDE) != 0) {
                changeMode(MODE_COPY_DECIDE);
                playArrowAnim(true);
                m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Title_SaveMenu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if ((pouch::g_PouchData->buttonTrigger & BUTTON_CANCEL) != 0) {
                m_Mode = MODE_SELECT;
                m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false,
                                                false, false);
                m_Cursor = m_Target;
                PutCursor(*this, m_Target);
                m_Target = -1;
                playArrowAnim(true);
                m_KeyGuideLayer.playAnim("Info_System_Key_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Title_SaveMenu_CopySlot_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        break;
    case MODE_COPY_DECIDE:
        m_Mode = MODE_COPY_ASK;
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Copy", ARROW_CHANNEL, false, false, false);
        break;
    case MODE_COPY_ASK:
        if (m_Message->m_State == msg::Message::STATE_IDLE) {
            OpenSelector(*this, "SaveSlot_Select_Copy", math::Vec3(0.0f, -295.0f, LAYER_Z), 1, false);
            m_Mode = MODE_COPY_WAIT;
        }
        break;
    case MODE_COPY_WAIT:
        if (m_Selector->m_State == 4) {
            if (m_Selector->getChoice() != 0) {
                changeMode(MODE_COPY_SELECT);
                CloseMessage(m_Message);
                playArrowAnim(true);
            } else {
                // Copying an empty slot deletes the slot copied to.
                if (!m_SlotHasData[m_Target]) {
                    save::g_Manager->m_Pouch->remove(m_Cursor, nullptr);
                } else {
                    save::g_Manager->m_Pouch->copy(m_Cursor, m_Target);
                }
                m_StartCursor = m_Cursor;
                m_LoadStep = LOAD_STEP_WAIT_SAVE;
                m_Mode = MODE_COPY_DONE;
            }
            m_Selector->close();
            m_Selector = nullptr;
        }
        break;
    case MODE_COPY_DONE:
        snd::se::Play("", "SE_SYS_Title_SaveMenu_CopySlot_Finish", snd::Fade(0.0f), 0.0f, 1.0f);
        m_Mode = MODE_COPY_DONE_WAIT;
        break;
    case MODE_COPY_DONE_WAIT:
        if (m_Message->isTextEnd()) {
            CloseMessage(m_Message);
            changeMode(MODE_SELECT);
            m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false, false,
                                            false);
            s32 target = m_Target;
            m_Target = -1;
            m_Cursor = target;
            playArrowAnim(true);
        }
        break;
    case MODE_DELETE_DECIDE:
        m_Mode = MODE_DELETE_ASK;
        break;
    case MODE_DELETE_ASK:
        if (m_Message->m_State == msg::Message::STATE_IDLE) {
            OpenSelector(*this, "SaveSlot_Select_Delete", math::Vec3(700.0f, -295.0f, LAYER_Z), 1, false);
            m_Mode = MODE_DELETE_WAIT;
        }
        break;
    case MODE_DELETE_WAIT:
        if (m_Selector->m_State == 4) {
            if (m_Selector->getChoice() != 0) {
                CancelDelete(*this);
            } else {
                m_Mode = MODE_DELETE_ASK2;
            }
            m_Selector->close();
            m_Selector = nullptr;
        }
        break;
    case MODE_DELETE_ASK2:
        if (m_Message->m_State == msg::Message::STATE_IDLE) {
            OpenSelector(*this, "SaveSlot_Select_Delete", math::Vec3(700.0f, -295.0f, LAYER_Z), 1, false);
            m_Mode = MODE_DELETE_WAIT2;
        }
        break;
    case MODE_DELETE_WAIT2:
        if (m_Selector->m_State == 4) {
            if (m_Selector->getChoice() != 0) {
                CancelDelete(*this);
            } else {
                save::g_Manager->m_Pouch->remove(m_Cursor, nullptr);
                m_StartCursor = m_Cursor;
                m_LoadStep = LOAD_STEP_WAIT_SAVE;
                m_Mode = MODE_DELETE_DONE;
            }
            m_Selector->close();
            m_Selector = nullptr;
        }
        break;
    case MODE_DELETE_DONE:
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Delete", snd::Fade(0.0f), 0.0f, 1.0f);
        save::g_Manager->m_Pouch->check(0, nullptr);
        m_Mode = MODE_DELETE_CHECK_0;
        break;
    case MODE_DELETE_CHECK_0:
    case MODE_DELETE_CHECK_1:
    case MODE_DELETE_CHECK_2:
    case MODE_DELETE_CHECK_3: {
        // No slot keeps a file: the settings go too.
        save::data::Pouch* pouch = save::g_Manager->m_Pouch;
        if (!pouch->m_IsMissing) {
            m_Mode = MODE_DELETE_DONE_WAIT;
        } else if (mode == MODE_DELETE_CHECK_0) {
            pouch->check(1, nullptr);
            m_Mode = MODE_DELETE_CHECK_1;
        } else if (mode == MODE_DELETE_CHECK_1) {
            pouch->check(2, nullptr);
            m_Mode = MODE_DELETE_CHECK_2;
        } else if (mode == MODE_DELETE_CHECK_2) {
            pouch->check(3, nullptr);
            m_Mode = MODE_DELETE_CHECK_3;
        } else {
            save::g_Manager->m_Config->requestRemove();
            m_Mode = MODE_DELETE_DONE_WAIT;
        }
        break;
    }
    case MODE_DELETE_DONE_WAIT:
        if (IsSaveIdle() && m_Message->isTextEnd()) {
            CloseMessage(m_Message);
            changeMode(MODE_SELECT);
            m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DecideToSelect", SLOT_STATE_CHANNEL, false, false,
                                            false);
        }
        break;
    case MODE_BACK:
        m_LoadStep = LOAD_STEP_FADE;
        m_NextStep = LOAD_STEP_TO_TITLE;
        break;
    }
    if (mode == m_Mode) {
        return;
    }
    // The window's text or message for the new mode (the one being moved to).
    switch (m_Mode == MODE_MOVE ? m_NextMode : m_Mode) {
    case MODE_SELECT:
        SetWindowText(*this, std::string("SaveSlot_Wdw_Select_Play"));
        break;
    case MODE_PLAY_DECIDE:
        SetWindowText(*this, std::string("SaveSlot_Wdw_Decide_Play"));
        break;
    case MODE_COPY_SELECT:
        SetWindowText(*this, std::string("SaveSlot_Wdw_Select_Copy"));
        break;
    case MODE_COPY_DECIDE:
    case MODE_DELETE_DECIDE:
        m_SubStep = 3;
        m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_Out", 0, false, false, false);
        return;
    case MODE_COPY_ASK: {
        msg::MessageParam param = MakeMessageParam();
        param.label = m_SlotHasData[m_Cursor] ? "SaveSlot_Wdw_Decide_Copy" : "SaveSlot_Wdw_Decide_Copy_ToNull";
        param.values[0] = m_Target + 1;
        param.values[1] = m_Cursor + 1;
        param.values[2] = m_Cursor + 1;
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        OpenMessage(*this, param);
        return;
    }
    case MODE_COPY_DONE: {
        msg::MessageParam param = {};
        param.clipScroll = true;
        param.label = "SaveSlot_Wdw_Copied";
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        m_Message->addText(param);
        return;
    }
    case MODE_DELETE_ASK: {
        msg::MessageParam param = {};
        param.clipScroll = true;
        param.label = "SaveSlot_Wdw_Decide_Delete";
        param.values[0] = m_Cursor + 1;
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        OpenDeleteMessage(*this, param);
        return;
    }
    case MODE_DELETE_ASK2: {
        msg::MessageParam param = MakeNumberParam(m_Cursor);
        param.label = "SaveSlot_Wdw_Decide_Delete2";
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        m_Message->addText(param);
        return;
    }
    case MODE_DELETE_DONE: {
        msg::MessageParam param = {};
        param.clipScroll = true;
        param.label = "SaveSlot_Wdw_Deleted";
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        m_Message->addText(param);
        return;
    }
    default:
        return;
    }
}

/** The window leaves with the slots on its Lct_Decide. */
void StartOut(C_Load& self) {
    snd::bgm::Stop(snd::GetDefineFloat("SND_FADE_VERY_SLOW"));
    as::g_Manager->stopScripts(false);
    self.m_BaseLayer.playAnim("SaveSlot_Layout_All_Out", 0, false, false, false);
    math::Vec3 decide = LocatorPos(self.m_BaseLayer, "Lct_Decide");
    for (s32 i = 0; i < C_Load::SAVE_SLOT_COUNT; i++) {
        self.m_BaseLayer.attach("Lct_Decide", &self.m_SlotLayers[i], self.m_SlotInPos[i] - decide);
        const math::Vec3& zero = math::Vec3::Zero();
        if (self.m_SlotLayers[i].m_Model != nullptr) {
            reinterpret_cast<nn::util::Vector3f&>(self.m_SlotLayers[i].m_Model->m_Translate) = zero;
        }
    }
    snd::se::Play("", "SE_SYS_Title_SaveMenu_Up", snd::Fade(0.0f), 0.0f, 1.0f);
}

/**
 * Runs the file select screen by its step: loading, choosing a slot, and starting, copying or deleting a
 * file.
 */
bool C_Load::exec() {
    switch (m_LoadStep) {
    case LOAD_STEP_CREATE:
        g_Wld->startGame();
        wld::res::g_ResManager->m_Category = RES_CATEGORY_SCENE;
        wld::res::g_ResManager->load<wld::res::ResScript>(LOAD_SCRIPT, false, true);
        CreateSaveSlot();
        m_LoadStep = LOAD_STEP_WAIT_LAYERS;
        // fallthrough
    case LOAD_STEP_WAIT_LAYERS:
        if (!wld::res::g_ResManager->isLoaded() || m_BaseLayer.m_Parts.empty() ||
            m_SlotLayers[0].m_Parts.empty() || m_SlotLayers[1].m_Parts.empty() ||
            m_SlotLayers[2].m_Parts.empty() || m_SlotLayers[3].m_Parts.empty() ||
            m_CursorLayer.m_Parts.empty() || m_KeyGuideLayer.m_Parts.empty()) {
            break;
        }
        m_BaseLayer.show();
        RunThread(m_Thread, "void load::start()");
        m_LoadStep = LOAD_STEP_WAIT_SCRIPT;
        // fallthrough
    case LOAD_STEP_WAIT_SCRIPT:
        if (IsRunning(m_Thread)) {
            break;
        }
        m_LoadStep = LOAD_STEP_WAIT_SAVE;
        // fallthrough
    case LOAD_STEP_WAIT_SAVE:
        if (!IsSaveIdle()) {
            break;
        }
        m_Cursor = 0;
        m_LoadStep = LOAD_STEP_READ_SLOT;
        // fallthrough
    case LOAD_STEP_READ_SLOT: {
        const s32 slot = m_Cursor;
        save::g_Manager->m_Pouch->read(slot, nullptr);
        m_LoadStep = LOAD_STEP_WAIT_SLOT;
        break;
    }
    case LOAD_STEP_WAIT_SLOT: {
        if (!IsSaveIdle()) {
            break;
        }
        save::data::Pouch* pouch = save::g_Manager->m_Pouch;
        if (!pouch->m_IsMissing) {
            if (m_Cursor == save::data::Pouch::SLOT_TEMP) {
                pouch->revertTemp();
            } else {
                pouch->revert();
            }
            m_Pouches[m_Cursor] = *pouch::g_PouchData;
            m_SlotHasData[m_Cursor] = true;
        } else {
            m_Pouches[m_Cursor].initWork();
            m_SlotHasData[m_Cursor] = false;
        }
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
    case LOAD_STEP_SELECT:
        updateSelect();
        break;
    case LOAD_STEP_START:
        StartOut(*this);
        m_LoadStep = LOAD_STEP_WAIT_OUT;
        // fallthrough
    case LOAD_STEP_WAIT_OUT:
        if (!IsAnimEnd(m_BaseLayer)) {
            break;
        }
        save::g_Manager->m_Pouch->initSlot();
        save::g_Manager->m_Pouch->read(m_Cursor, nullptr);
        RunThread(m_Thread, "void load::gamestart()");
        m_LoadStep = LOAD_STEP_WAIT_START;
        break;
    case LOAD_STEP_WAIT_START:
        if (!IsRunning(m_Thread) && IsSaveIdle()) {
            if (!save::g_Manager->m_Pouch->m_IsMissing) {
                m_LoadStep = LOAD_STEP_FADE;
                m_NextStep = LOAD_STEP_CONTINUE;
            } else {
                pouch::g_PouchData->initGame("GAMESTART", false);
                m_LoadStep = LOAD_STEP_FADE;
                m_NextStep = LOAD_STEP_NEW_GAME;
            }
        }
        break;
    case LOAD_STEP_FADE:
        m_LoadStep = LOAD_STEP_WAIT_FADE;
        // fallthrough
    case LOAD_STEP_WAIT_FADE:
        if (gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            m_LoadStep = m_NextStep;
        }
        break;
    case LOAD_STEP_NEW_GAME: {
        pouch::PouchData* data = pouch::g_PouchData;
        data->config.saveSlot = m_Cursor;
        SetSlot(save::g_Manager->m_Pouch, m_Cursor);
        save::g_Manager->m_Pouch->check(0, nullptr);
        m_LoadStep = LOAD_STEP_CHECK_0;
        break;
    }
    case LOAD_STEP_CHECK_0:
    case LOAD_STEP_CHECK_1:
    case LOAD_STEP_CHECK_2:
    case LOAD_STEP_CHECK_3: {
        if (!IsSaveIdle()) {
            break;
        }
        // With a file in any slot the new game starts with the prologue, else with the opening.
        save::data::Pouch* pouch = save::g_Manager->m_Pouch;
        if (!pouch->m_IsMissing) {
            pouch::g_PouchData->startMode = 0;
            as::g_Manager->stopScripts(false);
            m_Manager->m_Params->set("mapId", "aaa_00");
            m_Manager->m_Params->set("linkId", "prologue_from_the_start");
            m_Manager->m_NextLabel = "*マップチェンジ";
            m_Manager->m_ChangeRequest = true;
            return false;
        }
        if (m_LoadStep == LOAD_STEP_CHECK_0) {
            pouch->check(1, nullptr);
            m_LoadStep = LOAD_STEP_CHECK_1;
        } else if (m_LoadStep == LOAD_STEP_CHECK_1) {
            pouch->check(2, nullptr);
            m_LoadStep = LOAD_STEP_CHECK_2;
        } else if (m_LoadStep == LOAD_STEP_CHECK_2) {
            pouch->check(3, nullptr);
            m_LoadStep = LOAD_STEP_CHECK_3;
        } else {
            pouch::g_PouchData->startMode = 0;
            as::g_Manager->stopScripts(false);
            m_Manager->m_Params->set("mapId", "dmo_00");
            m_Manager->m_Params->set("linkId", "demo_op_short");
            m_Manager->m_NextLabel = "*マップチェンジ";
            m_Manager->m_ChangeRequest = true;
            return false;
        }
        break;
    }
    case LOAD_STEP_CONTINUE: {
        save::g_Manager->m_Pouch->revert();
        pouch::PouchData* data = pouch::g_PouchData;
        data->entryMode = 0;
        const s32 slot = m_Cursor;
        data->config.saveSlot = slot;
        SetSlot(save::g_Manager->m_Pouch, slot);
        if (m_Cursor != save::data::Pouch::SLOT_TEMP) {
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
        }
        pouch::g_PouchData->startMode = 1;
        if (!pouch::g_PouchData->nextFadeInfo.name.empty()) {
            fade::g_Manager->setNextRun(0, pouch::g_PouchData->nextFadeInfo.name.c_str(), pouch::g_PouchData->nextFadeInfo.msec);
        }
        as::g_Manager->stopScripts(false);
        m_Manager->m_Params->set("mapId", pouch::g_PouchData->mapName.c_str());
        m_Manager->m_Params->set("linkId", pouch::g_PouchData->beroName.c_str());
        m_Manager->m_NextLabel = "*マップチェンジ";
        m_Manager->m_ChangeRequest = true;
        return false;
    }
    case LOAD_STEP_TO_BOOT:
        m_Manager->m_NextLabel = "起動メニューに戻る";
        m_Manager->m_ChangeRequest = true;
        return false;
    case LOAD_STEP_TO_TITLE:
        m_Manager->m_NextLabel = "*タイトル";
        m_Manager->m_ChangeRequest = true;
        return false;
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

/**
 * Plays the arrow animation of the slot under the cursor: how it points from slot m_Cursor to m_Target,
 * or its "off" animation.
 */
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

/** Shows the key guide of the current mode, with its sound when `sound` is set. */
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

/**
 * Moves the cursor over the two rows of two slots with the directions pressed this frame; true when it
 * moved.
 */
bool C_Load::moveCursor() {
    s32 prev;
    s32 next;
    // FAKE: `btn` is bound to w10, the register it has in main.
    register u32 btn asm("w10") = pouch::g_PouchData->buttonTrigger;
    FAKE_VALUE(btn);
    if ((btn & BUTTON_LEFT_RIGHT) != 0) {
        prev = m_Cursor;
    do_lr:
        // The other slot of the row.
        next = prev / 2 * 2 + (prev + 1) % 2;
        m_Cursor = next;
    } else {
        u32 stick = pouch::g_PouchData->stickTrigger;
        // FAKE: the annotation hides `(btn & BUTTON_UP_DOWN) != 0` from the optimiser.
        bool ud = __builtin_annotation((btn & BUTTON_UP_DOWN) != 0, "fake");
        prev = m_Cursor;
        if (ud) {
            if ((stick & STICK_LEFT_RIGHT) != 0) {
                goto do_lr;
            }
        } else {
            if ((stick & STICK_LEFT_RIGHT) != 0) {
                goto do_lr;
            }
            if ((stick & STICK_UP_DOWN) == 0) {
                next = prev;
                goto done_move;
            }
        }
        // The other slot of the column.
        next = prev % 2 + (prev / 2 + 1) % 2 * 2;
        m_Cursor = next;
    }
done_move:
    if (m_Mode == MODE_KEY_TYPE_M) {
        // The slot being copied cannot be picked.
        if (next == m_Target) {
            // FAKE: the annotation hides `prev` from the optimiser.
            next = __builtin_annotation(prev, "fake");
            m_Cursor = prev;
        }
        if (prev != next) {
            playArrowAnim(false);
        }
    }
    s32 cur = m_Cursor;
    // FAKE: the annotation hides `cur` from the optimiser.
    s32 retCur = __builtin_annotation(cur, "fake");
    if (prev != cur) {
        m_SlotLayers[prev].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false, false, false);
        m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DefaultToSelect", SLOT_STATE_CHANNEL, false, false, false);
        gfx::lct::Locator* locator = m_SlotLayers[m_Cursor].findLocator("Lct_C_");
        if (m_CursorLayer.m_Model != nullptr) {
            const nn::util::Vector3f& pos = locator != nullptr
                                                ? locator->m_WorldPos
                                                : nn::util::Vector3f::ConstantZero;
            reinterpret_cast<nn::util::Vector3f&>(m_CursorLayer.m_Model->m_Translate) = pos;
        }
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return prev != retCur;
}

/**
 * Opens the slot window: the slots move in from their "out" places with the slot the pouch was saved to
 * selected.
 */
void C_Load::openWindow() {
    m_Cursor = pouch::g_PouchData->config.saveSlot;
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
                              ? outLct->m_WorldPos
                              : nn::util::Vector3f::ConstantZero;
        gfx::lct::Locator* inLct = m_BaseLayer.findLocator(in.c_str());
        m_SlotInPos[i] = inLct != nullptr
                             ? inLct->m_WorldPos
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

/** Shows pouch `pouch` on slot `slot`'s layer. */
void C_Load::setupSlot(s32 slot, s32 pouchIndex) {
    ui::Layer& layer = m_SlotLayers[slot];
    pouch::PouchData data = m_Pouches[pouchIndex];
    bool hasData = m_SlotHasData[pouchIndex];

    std::string type = "SaveSlot_Type_";
    type += std::to_string(slot + 1);
    layer.playAnim(type.c_str(), 0, false, false, false);
    layer.playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
    layer.setText("Txt_SlotTitle", "SaveSlot_SlotTitle", slot + 1, 0, 0, 0, 0);

    if (!hasData) {
        layer.playAnim("SaveSlot_IconParty_Off", 3, false, false, false);
        layer.playAnim("SaveSlot_Info_Null", 4, false, false, false);
        layer.playAnim("SaveSlot_StarStone_Open", 5, false, false, false);
        layer.setAnimSpeed(5, 0.0f);
        layer.setAnimFrame(5, 0.0f);
        return;
    }

    // Mario's icon: frames 0-8 by the emblems equipped (L, W, both) and whether a gold emblem
    // is; 4 is Shadow Mario.
    layer.playAnim("SaveSlot_IconMAR_Type", 2, false, false, false);
    layer.setAnimSpeed(2, 0.0f);
    s32 gold = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
            gold++;
        }
    }
    const bool isGold = gold > 0;
    u32 marioFrame;
    if (data.kagemarioMode) {
        marioFrame = 4;
    } else if (data.isLWEmblemEquipped()) {
        marioFrame = isGold ? 8 : 3;
    } else {
        s32 l = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_L") {
                l++;
            }
        }
        if (l > 0) {
            marioFrame = isGold ? 6 : 1;
        } else {
            s32 w = 0;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (data.equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_W") {
                    w++;
                }
            }
            if (w <= 0) {
                marioFrame = isGold ? 5 : 0;
            } else {
                // FAKE: an empty asm, so that the code before and after it is not merged or moved.
                FAKE_BARRIER();
                marioFrame = isGold ? 7 : 2;
            }
        }
    }
    layer.setAnimFrame(2, static_cast<f32>(marioFrame));

    // The partner following Mario; the Yoshi's frame is by its colour.
    s32 party = data.followingParty;
    if (party == 0) {
        layer.playAnim("SaveSlot_IconParty_Off", 3, false, false, false);
    } else {
        layer.playAnim("SaveSlot_IconParty_Type", 3, false, false, false);
        layer.setAnimSpeed(3, 0.0f);
        switch (party) {
        case 1:
            layer.setAnimFrame(3, 0.0f);
            break;
        case 2:
            layer.setAnimFrame(3, 1.0f);
            break;
        case 3:
            layer.setAnimFrame(3, 2.0f);
            break;
        case pouch::PARTY_YOSHI:
            switch (data.party[pouch::PARTY_YOSHI].color) {
            case 0:
                layer.setAnimFrame(3, 3.0f);
                break;
            case 1:
                layer.setAnimFrame(3, 7.0f);
                break;
            case 2:
                layer.setAnimFrame(3, 8.0f);
                break;
            case 3:
                layer.setAnimFrame(3, 9.0f);
                break;
            case 4:
                layer.setAnimFrame(3, 10.0f);
                break;
            case 5:
                layer.setAnimFrame(3, 11.0f);
                break;
            case 6:
                layer.setAnimFrame(3, 12.0f);
                break;
            }
            break;
        case 5:
            layer.setAnimFrame(3, 4.0f);
            break;
        case 6:
            layer.setAnimFrame(3, 5.0f);
            break;
        case 7:
            layer.setAnimFrame(3, 6.0f);
            break;
        }
    }

    // Cleared once the story reached STG9_01.
    const char* info = pouch::GetGswEventNo(data.gswEvent, 0) >= pouch::GetGswEventNo("STG9_01", 0)
                           ? "SaveSlot_Info_Clear"
                           : "SaveSlot_Info_NoClear";
    layer.playAnim(info, 4, false, false, false);

    // The crystal stars held.
    layer.playAnim("SaveSlot_StarStone_Open", 5, false, false, false);
    layer.setAnimSpeed(5, 0.0f);
    {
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
    stars.clear();
    layer.setAnimFrame(5, starCount);
    }

    layer.setText("Txt_Level_Num", "SaveSlot_Level_Num", data.level, 0, 0, 0, 0);
    // The hours and the minutes each from their own conversion of the play time; past 9999 hours it
    // shows 9999:59.
    u32 seconds = static_cast<u32>(nn::os::ConvertToTimeSpan(nn::os::Tick{data.playTime}).m_NanoSeconds / 1000000000);
    s32 hours = seconds / 3600;
    s32 minutes = static_cast<u32>(nn::os::ConvertToTimeSpan(nn::os::Tick{data.playTime}).m_NanoSeconds / 1000000000) % 3600 / 60;
    if (seconds >= 36000000) {
        hours = 9999;
        minutes = 59;
    }
    layer.setText("Txt_Playtime_Num", "SaveSlot_Playtime_Num", hours, minutes, 0, 0, 0);
    layer.setText("Txt_Lastplay_Num", "SaveSlot_Lastplay_Num", data.year, data.month, data.day, data.hour,
                  data.minute);
}

/**
 * Starts moving the slots towards mode `mode`: m_Mode becomes 1 (moving) until the timer runs out, and
 * each slot's target place is picked from the base layer's locators.
 */
void C_Load::changeMode(s32 mode) {
    m_Mode = 1;
    m_NextMode = mode;
    m_Timer = 0.0f;
    m_CursorLayer.hide();
    // FAKE: the cursor's address kept apart (docs/FAKES.md): main reads it from a base of its own.
    s32* cursor = &m_Cursor;
    FAKE_VALUE(cursor);
    switch (m_NextMode) {
    case MODE_KEY_TYPE_L:
    case MODE_KEY_TYPE_M:
        // Back into the window.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            std::string in = "Lct_In_";
            in += std::to_string(i + 1).c_str();
            m_SlotInPos[i] = LocatorPos(m_BaseLayer, in.c_str());
        }
        break;
    case 3:
        // The slot picked to play (3) goes to the middle, the others out.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (i == *cursor) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Decide");
            } else {
                std::string out = "Lct_Out_";
                out += std::to_string(i + 1).c_str();
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
            }
        }
        break;
    case 13:
        // The slot picked to delete (13) goes to the middle, the others out.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (i == *cursor) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Delete");
            } else {
                std::string out = "Lct_Out_";
                out += std::to_string(i + 1).c_str();
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
            }
        }
        break;
    case 8:
        // Copying: the slot copied to and the slot copied from.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            if (i == *cursor) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Copy");
            } else if (i == m_Target) {
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, "Lct_Original");
            } else {
                std::string out = "Lct_Out_";
                out += std::to_string(i + 1).c_str();
                m_SlotInPos[i] = LocatorPos(m_BaseLayer, out.c_str());
            }
        }
        break;
    case 24:
        // The window closes: every slot out.
        for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
            std::string out = "Lct_Out_";
            out += std::to_string(i + 1).c_str();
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
