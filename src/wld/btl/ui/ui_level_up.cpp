// The level-up screen after a battle (RTTI wld::btl::ui::UILevelUp).

#include <cstring>

#include "fake.h"
#include "math/interp.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"
#include "wld/chr/manager.h"
#include "wld/res/res.h"

/** Names `object` (as in src/wld/btl/mobj/manager.cpp; the class is complete here). */
inline wld::btl::mobj::MobjHandle::MobjHandle(Mobj* object) : Handle<Mobj>(object) {}

namespace wld {
namespace btl {
namespace unit {
/** The battle's script that runs the win events (defined in src/wld/btl/seq_phase.cpp's unit). */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) res::ResHandle g_WinScript;
}  // namespace unit

namespace ui {

/** Sets the panels, lights and texts up. */
// FAKE: noinline: the original's Manager::createUIs calls it as a function.
__attribute__((noinline)) UILevelUp::UILevelUp(Manager* manager)
    : UIBase(manager), m_Layout(nullptr), m_Trans(nullptr), m_SelectObjects{},
      m_SelectIndex(LEVEL_UP_SELECT_NONE), m_State(LEVEL_UP_STATE_NONE) {
    std::strcpy(m_Name, "UILevelUp");
}

/** The stage object called `name` (StageWork::findObject without its bound). */
static StageObject* FindStageObject(const char* name) {
    StageObject* object = g_BattleWork->m_StageWork->m_Objects;
    while (object->m_Id == 0 || std::strcmp(object->m_FixData->m_Name, name) != 0) {
        object++;
    }
    return object;
}

/** Whether the chr is in the scene and ready (not removed). */
static inline bool IsLive(const chr::Chr& obj) {
    return obj.m_ExistState != chr::EXIST_STATE_REMOVED && obj.m_StateReady;
}

/** The battle map object called `name`, or none. */
static mobj::MobjHandle FindMobj(const char* name) {
    auto& list = g_BattleWork->m_MobjManager->m_ChrList;
    for (auto it = list.begin(); it != list.end(); ++it) {
        mobj::Mobj* object = chr::DynamicCast<mobj::Mobj>(&*it);
        if (IsLive(*object) && std::strcmp(object->m_Name, name) == 0) {
            return mobj::MobjHandle(object);
        }
    }
    return mobj::MobjHandle();
}

/** Plays the animation and the light animation `name` on a stage light. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) void ChangeLight(mobj::MobjHandle& light, const char* name) {
    if (light.get() == nullptr) {
        return;
    }
    light->changeAnime(name, 0, 0.0f, false, false);
    light->changeLightAnime(name, 0);
}

/** Whether the light animation of `object`'s model has ended: it neither plays nor has looped. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) bool IsLightAnimeEnd(mobj::Mobj* object) {
    gfx::models::DefaultObj* obj = object->m_ModelLoads.m_Model.get()->getCurrentObj();
    if (obj->m_LightAnim == nullptr) {
        return true;
    }
    bool playing = obj->m_LightAnim->m_Anims[0].m_IsPlaying;
    bool looped = obj->m_LightAnim->m_Anims[0].m_IsLooped;
    return !(playing && !looped);
}

/** The material of the stage panel `select` whose bake fade shows the decided one. */
static inline const char* PlateMaterial(s32 select) {
    switch (select) {
    case LEVEL_UP_SELECT_HP:
        return "Mt_LvUpPlateA";
    case LEVEL_UP_SELECT_FP:
        return "Mt_LvUpPlateB";
    case LEVEL_UP_SELECT_BP:
        return "Mt_LvUpPlateC";
    default:
        return nullptr;
    }
}

/**
 * Turns a stage light that has finished turning on ("C1_ON_C2") to its lit loop ("C2"), and one that has
 * finished turning off to its dark one ("C1").
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) void UpdateLight(mobj::MobjHandle& light, bool keepNullPaths = false) {
    mobj::Mobj* object = light.get();
    if (object == nullptr) {
        return;
    }
    const char* anime = object->m_ModelLoads.m_LightAnimeNames[0].c_str();
    const char* next;
    if (std::strcmp(anime, "C1_ON_C2") == 0) {
        if (!IsLightAnimeEnd(object)) {
            return;
        }
        next = "C2";
    } else if (std::strcmp(anime, "C2_OFF_C1") == 0) {
        if (!IsLightAnimeEnd(object)) {
            return;
        }
        next = "C1";
    } else {
        return;
    }
    object->changeAnime(next, 0, 0.0f, false, false);
    mobj::Mobj* lit = light.get();
    if (keepNullPaths) {
        FAKE_VALUE(lit); // FAKE: the original keeps the null tests of the lookup for the HP light
    }
    lit->changeLightAnime(next, 0);
}

/** Closes the action command's help display. */
static inline void CloseHelp() {
    g_ACHelpDisp.m_Message = nullptr;
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
}

UILevelUp::~UILevelUp() {}

/** Loads the "Level Up" title and the three blocks for HP, FP and BP. */
void UILevelUp::entry() {
    m_State = LEVEL_UP_STATE_NONE;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->loadModel("base", "ui/battle", "Result_LvUp_Layout");
    m_Trans = new UILayer(m_Manager);
    addChild(m_Trans);
    m_Trans->loadModel("base", "ui/battle", "Result_LvUp_Trans");
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        m_SelectObjects[i].m_Layer = new UILayer(m_Manager);
        addChild(m_SelectObjects[i].m_Layer);
        m_SelectObjects[i].m_Layer->loadModel("base", "ui/battle", "Result_LvUp_Unit");
    }
    UIBase::entry();
}

/** Frees the screen. */
void UILevelUp::release() {
    UIBase::release();
}

/** Moves the chosen block to the middle, where it grows and bounces, and turns the spotlights on and off. */
void UILevelUp::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != LEVEL_UP_STATE_SELECT) {
        return;
    }
    math::Vec3 select = m_Layout->getLocatorWorldPos("Lct_Select");
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        SelectObject& object = m_SelectObjects[i];
        switch (object.m_State) {
        case LEVEL_UP_OBJECT_STATE_MOVE:
            // The decided object moves to Lct_Select and grows over a second, its panel lit.
            object.m_Time += pouch::g_PouchData->fieldTimeStep;
            object.m_Position.set_x(IntplValue(object.m_Position.get_x(), select.get_x(), math::MOVE_TYPE_DOUBLE_DECEL,
                                               static_cast<s32>(object.m_Time), 60, false));
            object.m_Position.set_y(IntplValue(object.m_Position.get_y(), select.get_y(), math::MOVE_TYPE_DOUBLE_DECEL,
                                               static_cast<s32>(object.m_Time), 60, false));
            object.m_ScaleRate = IntplValue(1.0f, 1.2f, math::MOVE_TYPE_DOUBLE_DECEL, static_cast<s32>(object.m_Time),
                                            60, false);
            if (const char* material = PlateMaterial(i)) {
                (*object.m_Panel)->setBakeFade(material, object.m_Time / 60.0f);
            }
            if (object.m_Time >= 60.0f) {
                object.m_Time = 0.0f;
                object.m_State = LEVEL_UP_OBJECT_STATE_WAIT;
            }
            break;
        case LEVEL_UP_OBJECT_STATE_WAIT:
            object.m_Time += pouch::g_PouchData->fieldTimeStep;
            if (object.m_Time >= 10.0f) {
                object.m_Time = 0.0f;
                object.m_State = LEVEL_UP_OBJECT_STATE_BOUND;
            }
            break;
        case LEVEL_UP_OBJECT_STATE_BOUND: {
            object.m_Time += pouch::g_PouchData->fieldTimeStep;
            f32 angle = IntplValue(0.0f, 180.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(object.m_Time), 20, false);
            object.m_Bounce = nn::util::SinEst(angle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180)) * 2.0f;
            if (object.m_Time >= 20.0f) {
                object.m_Layer->changeAnime("Result_LvUp_Unit_Decide2", 1, 0, 0.0f);
                object.m_Visible = false;
                object.m_State = LEVEL_UP_OBJECT_STATE_DECIDED;
            }
            break;
        }
        case LEVEL_UP_OBJECT_STATE_DECIDED:
            if (object.m_Layer->getAnimeFrame(1) < 14.0f) {
                object.m_Visible = false;
            } else {
                object.m_Visible = true;
            }
            break;
        case LEVEL_UP_OBJECT_STATE_OFF:
            object.m_Visible = false;
            break;
        default:
            object.m_Visible = true;
            break;
        }
    }
    // The lights run on from turning on or off to lit or dark.
    UpdateLight(*m_Lights[LEVEL_UP_SELECT_HP], true);
    UpdateLight(*m_Lights[LEVEL_UP_SELECT_FP]);
    UpdateLight(*m_Lights[LEVEL_UP_SELECT_BP]);
}

/**
 * Draws the title and the three blocks with their value now and after the choice, and explains the chosen one
 * in the help window.
 */
void UILevelUp::draw() {
    UIBase::draw();
    if (m_State != LEVEL_UP_STATE_CLOSE && m_State != LEVEL_UP_STATE_SELECT) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    m_Trans->setText("Battle_LvUp", "Txt_LvUp", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    m_Trans->setText("Battle_LvUp", "Txt_LvUp_Thick", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    m_Trans->show();
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        SelectObject& object = m_SelectObjects[i];
        if (!object.m_Visible) {
            object.m_Layer->hide();
            object.m_Panel->get()->hide();
            continue;
        }
        // FAKE: the block's position and the panel's are lane shuffles written out over one base with only x
        // and w set.
        math::Vec3 pos = object.m_Position;
        float32x4_t xw = vsetq_lane_f32(0.0f, __builtin_shufflevector(pos._v, pos._v, 0, -1, -1, -1), 3);
        f32 y = pos.get_y();
        object.m_Layer->m_Position._v = __builtin_shufflevector(xw, pos._v, 0, 5, 6, 3);
        object.m_Layer->m_Scale = object.m_Scale * object.m_ScaleRate;
        object.m_Layer->show();
        // The panel stands under the block, raised by the bounce.
        object.m_Panel->get()->m_Position._v =
            vsetq_lane_f32(pos.get_z(), vsetq_lane_f32(y - 3.0f + object.m_Bounce, xw, 1), 2);
        mobj::Mobj* panel = object.m_Panel->get();
        static const math::Vec3 s_One(nn::util::Vector3f::ConstantOne);
        panel->m_Scale = s_One * object.m_ScaleRate;
        object.m_Panel->get()->show();
        if (i == LEVEL_UP_SELECT_HP) {
            object.m_Layer->setText("Battle_LvUp_Block_01", "Txt_HP", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            object.m_Layer->setText("Battle_LvUp_Block_01", "Txt_HP_Thick", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        } else if (i == LEVEL_UP_SELECT_FP) {
            object.m_Layer->setText("Battle_LvUp_Block_02", "Txt_FP", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            object.m_Layer->setText("Battle_LvUp_Block_02", "Txt_FP_Thick", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        } else if (i == LEVEL_UP_SELECT_BP) {
            object.m_Layer->setText("Battle_LvUp_Block_03", "Txt_BP", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            object.m_Layer->setText("Battle_LvUp_Block_03", "Txt_BP_Thick", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        }
        object.m_Layer->setText("Battle_LvUp_Num_01", object.m_Value, object.m_ValueText, 0x100, "Txt_Num1",
                                TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        object.m_Layer->setText("Battle_LvUp_Num_01", object.m_Value, object.m_ValueText, 0x100, "Txt_Num1_Thick",
                                TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        object.m_Layer->setText("Battle_LvUp_Num_02", object.m_NextValue, object.m_NextValueText, 0x100, "Txt_Num2",
                                TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        object.m_Layer->setText("Battle_LvUp_Num_02", object.m_NextValue, object.m_NextValueText, 0x100,
                                "Txt_Num2_Thick", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    }
    // The help explains the stat selected, or that it cannot rise further.
    const char* help = "help_btl_levelup_select";
    switch (m_SelectIndex) {
    case LEVEL_UP_SELECT_HP:
        help = pouch->maxHpBase >= 200 ? "helperr_btl_levelup_hp" : "help_btl_levelup_hp";
        break;
    case LEVEL_UP_SELECT_FP:
        help = pouch->maxFpBase >= 200 ? "helperr_btl_levelup_fp" : "help_btl_levelup_fp";
        break;
    case LEVEL_UP_SELECT_BP:
        help = pouch->maxBp >= 99 ? "helperr_btl_levelup_bp" : "help_btl_levelup_bp";
        break;
    case LEVEL_UP_SELECT_NONE:
        break;
    default:
        return;
    }
    g_ACHelpDisp.m_Message = help;
}

/** Does nothing: the screen opens with the curtain. */
void UILevelUp::show() {}

/** Hides the screen and closes the help window. */
void UILevelUp::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    m_Trans->hide();
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        m_SelectObjects[i].m_Layer->hide();
        m_SelectObjects[i].m_Panel->get()->hide();
    }
    CloseHelp();
}

/** Shows the level-up title and lets the curtain come down. */
void UILevelUp::startEntryClose() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
    m_Layout->m_Scale = math::Vec3(0.025f, 0.025f, 0.025f);
    m_Layout->m_Position = math::Vec3(0.0f, 8.0f, 0.0f);
    m_Trans->m_Position = math::Vec3(0.0f, 8.0f, 9.0f);
    m_Trans->m_Scale = math::Vec3(0.025f, 0.025f, 0.025f);
    m_Trans->changeAnime("Result_LvUp_Trans_IO", 0, 0, 0.0f);
    m_Trans->show();
    snd::se::Play("", "SE_BTL_CMN_LvUp_Caption", snd::Fade(0.0f), 50.0f, 1.0f);
    // The curtain comes down.
    StageObject* curtain = FindStageObject("curtain_b");
    curtain->m_Mobj.operator->()->changeAnime("閉じる", 0, 0.0f, true, false);
    curtain->m_Flags &= ~STAGE_OBJECT_FLAG_HIDE;
    snd::se::Play("", "SE_BTL_CMN_LvUp_Curtain_Close", snd::Fade(0.0f), 0.0f, 1.0f);
    g_BattleWork->m_StageData->changeSubRenderParams("C1", 500.0f);
    unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_close_curtain_callback", 0,
                   "btl_win_close_curtain_callback", 0);
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        m_SelectObjects[i].m_Visible = false;
    }
    m_State = LEVEL_UP_STATE_CLOSE;
}

/**
 * Opens the curtain on the level-up choice: sets up the three blocks (5 more HP or FP up to 200, 3 more BP up
 * to 99) and their spotlights, still dark.
 */
void UILevelUp::startEntryOpen() {
    CommandWork* command = g_BattleWork->m_Command;
    pouch::PouchData* pouch = pouch::g_PouchData;
    math::Vec3 hp = m_Layout->getLocatorWorldPos("Lct_HP");
    math::Vec3 fp = m_Layout->getLocatorWorldPos("Lct_FP");
    math::Vec3 bp = m_Layout->getLocatorWorldPos("Lct_BP");
    // Each object shows the stat now and after a level up: 5 more HP or FP below 200, 3 more BP
    // below 99.
    SelectObject& hpObject = m_SelectObjects[LEVEL_UP_SELECT_HP];
    hpObject.m_State = LEVEL_UP_OBJECT_STATE_NONE;
    m_SelectObjects[LEVEL_UP_SELECT_FP].m_Position = fp;
    m_SelectObjects[LEVEL_UP_SELECT_BP].m_Position = bp;
    hpObject.m_Position = hp;
    const math::Vec3 scale(0.025f, 0.025f, 1.0f);
    m_SelectObjects[LEVEL_UP_SELECT_FP].m_Scale = scale;
    m_SelectObjects[LEVEL_UP_SELECT_BP].m_Scale = scale;
    hpObject.m_Scale = scale;
    hpObject.m_Value = pouch::g_PouchData->maxHp;
    hpObject.m_NextValue = pouch->maxHpBase >= 200 ? hpObject.m_Value : hpObject.m_Value + 5;
    hpObject.m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    (*hpObject.m_Panel)->changeAnime("静止", 1, 0.0f, false, false);
    SelectObject& fpObject = m_SelectObjects[LEVEL_UP_SELECT_FP];
    fpObject.m_State = LEVEL_UP_OBJECT_STATE_NONE;
    hpObject.m_ScaleRate = 1.0f;
    fpObject.m_Value = pouch::g_PouchData->maxFp;
    fpObject.m_NextValue = pouch->maxFpBase >= 200 ? fpObject.m_Value : fpObject.m_Value + 5;
    fpObject.m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    (*fpObject.m_Panel)->changeAnime("静止", 1, 0.0f, false, false);
    fpObject.m_ScaleRate = 1.0f;
    SelectObject& bpObject = m_SelectObjects[LEVEL_UP_SELECT_BP];
    bpObject.m_State = LEVEL_UP_OBJECT_STATE_NONE;
    bpObject.m_Value = pouch->maxBp;
    bpObject.m_NextValue = bpObject.m_Value >= 99 ? bpObject.m_Value : bpObject.m_Value + 3;
    bpObject.m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    (*bpObject.m_Panel)->changeAnime("静止", 1, 0.0f, false, false);
    bpObject.m_ScaleRate = 1.0f;
    m_SelectIndex = LEVEL_UP_SELECT_NONE;
    command->m_LvupDispFlags |= seq::BTLSEQEND_DISPFLAG_LVUP_SELECT;
    // The curtain goes up.
    StageObject* curtain = FindStageObject("curtain_b");
    curtain->m_Mobj->changeAnime("開く", 0, 0.0f, true, false);
    curtain->m_Flags &= ~STAGE_OBJECT_FLAG_HIDE;
    snd::se::Play("", "SE_BTL_CMN_LvUp_Curtain_Open", snd::Fade(0.0f), 0.0f, 1.0f);
    g_BattleWork->m_StageData->changeSubRenderParams("C2", 500.0f);
    unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_open_curtain_callback", 0,
                   "btl_win_open_curtain_callback", 0);
    if (!(g_BattleWork->m_BattleFlags2 & BATTLE_FLAG2_NO_GFX_SUB_PARAM)) {
        // The three lights over the objects start dark.
        *m_Lights[LEVEL_UP_SELECT_HP] = FindMobj("lvup_light_select_hp");
        *m_Lights[LEVEL_UP_SELECT_FP] = FindMobj("lvup_light_select_fp");
        *m_Lights[LEVEL_UP_SELECT_BP] = FindMobj("lvup_light_select_bp");
        for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
            (*m_Lights[i])->changeAnime("C1", 0, 0.0f, false, false);
        }
        for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
            (*m_Lights[i])->changeLightAnime("C1", 0);
        }
        (*m_Lights[LEVEL_UP_SELECT_HP])->m_Position = math::Vec3(-11.0f, 8.0f, 0.0f);
        (*m_Lights[LEVEL_UP_SELECT_FP])->m_Position = math::Vec3(0.0f, 8.0f, 0.0f);
        (*m_Lights[LEVEL_UP_SELECT_BP])->m_Position = math::Vec3(11.5f, 8.0f, 0.0f);
        for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
            (*m_Lights[i])->show();
        }
    }
    m_State = LEVEL_UP_STATE_SELECT;
    // Unknown: what state 7 of the help display is (not among ACHELP_STATE_*).
    if (g_ACHelpDisp.m_State != 7) {
        g_ACHelpDisp.m_Closing = false;
        g_ACHelpDisp.m_State = 7;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
}

/** Moves the choice to HP, with its spotlight. */
void UILevelUp::selectHP() {
    if (m_SelectIndex != LEVEL_UP_SELECT_HP) {
        snd::se::Play("", "SE_BTL_CMN_LvUp_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    ChangeLight(*m_Lights[LEVEL_UP_SELECT_HP], "C1_ON_C2");
    if (m_SelectIndex == LEVEL_UP_SELECT_FP) {
        ChangeLight(*m_Lights[LEVEL_UP_SELECT_FP], "C2_OFF_C1");
    }
    m_SelectObjects[LEVEL_UP_SELECT_HP].m_Layer->changeAnime("Result_LvUp_Unit_Select", 1, 0, 0.0f);
    m_SelectObjects[LEVEL_UP_SELECT_FP].m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    m_Layout->changeAnime("Result_LvUp_Layout_Select_FPtoHP", 0, 0, 0.0f);
    m_SelectIndex = LEVEL_UP_SELECT_HP;
}

/** Moves the choice to FP, with its spotlight. */
void UILevelUp::selectFP() {
    if (m_SelectIndex != LEVEL_UP_SELECT_FP) {
        snd::se::Play("", "SE_BTL_CMN_LvUp_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_SelectObjects[LEVEL_UP_SELECT_FP].m_Layer->changeAnime("Result_LvUp_Unit_Select", 1, 0, 0.0f);
    m_SelectObjects[LEVEL_UP_SELECT_HP].m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    m_SelectObjects[LEVEL_UP_SELECT_BP].m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    // The light that was on goes off: each arm tests its handle, and one call through the handle
    // after them changes its animation (no second test).
    mobj::MobjHandle* light = nullptr;
    if (m_SelectIndex == LEVEL_UP_SELECT_HP) {
        m_Layout->changeAnime("Result_LvUp_Layout_Select_HPtoFP", 0, 0, 0.0f);
        if (m_Lights[LEVEL_UP_SELECT_HP]->get() != nullptr) {
            light = &*m_Lights[LEVEL_UP_SELECT_HP];
            // FAKE: hides the handle's address, so that the shared call reads the handle again, as in the original;
            // the assume drops the null test again.
            FAKE_VALUE(light);
            __builtin_assume(light != nullptr);
        }
    } else if (m_SelectIndex == LEVEL_UP_SELECT_BP) {
        m_Layout->changeAnime("Result_LvUp_Layout_Select_BPtoFP", 0, 0, 0.0f);
        if (m_Lights[LEVEL_UP_SELECT_BP]->get() != nullptr) {
            light = &*m_Lights[LEVEL_UP_SELECT_BP];
            // FAKE: hides the handle's address, so that the shared call reads the handle again, as in the original;
            // the assume drops the null test again.
            FAKE_VALUE(light);
            __builtin_assume(light != nullptr);
        }
    }
    if (light != nullptr) {
        (*light)->changeAnime("C2_OFF_C1", 0, 0.0f, false, false);
        (*light)->changeLightAnime("C2_OFF_C1", 0);
    }
    m_SelectIndex = LEVEL_UP_SELECT_FP;
    ChangeLight(*m_Lights[LEVEL_UP_SELECT_FP], "C1_ON_C2");
}

/** Moves the choice to BP, with its spotlight. */
void UILevelUp::selectBP() {
    if (m_SelectIndex != LEVEL_UP_SELECT_BP) {
        snd::se::Play("", "SE_BTL_CMN_LvUp_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        if (m_SelectIndex == LEVEL_UP_SELECT_FP) {
            ChangeLight(*m_Lights[LEVEL_UP_SELECT_FP], "C2_OFF_C1");
        }
    }
    m_SelectObjects[LEVEL_UP_SELECT_BP].m_Layer->changeAnime("Result_LvUp_Unit_Select", 1, 0, 0.0f);
    m_SelectObjects[LEVEL_UP_SELECT_FP].m_Layer->changeAnime("Result_LvUp_Unit_Default", 1, 0, 0.0f);
    m_Layout->changeAnime("Result_LvUp_Layout_Select_FPtoBP", 0, 0, 0.0f);
    m_SelectIndex = LEVEL_UP_SELECT_BP;
    ChangeLight(*m_Lights[LEVEL_UP_SELECT_BP], "C1_ON_C2");
}

/** Moves the selection between the three stat objects (_lvup_object_select_move). */
void UILevelUp::startSelectMove() {
    if (m_SelectIndex == LEVEL_UP_SELECT_NONE) {
        return;
    }
    // The decided object's panel turns; the layout moves back to the middle.
    (*m_SelectObjects[m_SelectIndex].m_Panel)->changeAnime("回転", 1, 0.0f, false, false);
    if (m_SelectIndex == LEVEL_UP_SELECT_HP) {
        m_Layout->changeAnime("Result_LvUp_Layout_Select_HPtoFP", 0, 0, 0.0f);
    } else if (m_SelectIndex == LEVEL_UP_SELECT_BP) {
        m_Layout->changeAnime("Result_LvUp_Layout_Select_BPtoFP", 0, 0, 0.0f);
    }
    // The other objects go off.
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        if (static_cast<u32>(i) != m_SelectIndex) {
            m_SelectObjects[i].m_Visible = false;
            m_SelectObjects[i].m_State = LEVEL_UP_OBJECT_STATE_OFF;
        }
    }
    SelectObject& object = m_SelectObjects[m_SelectIndex];
    object.m_State = LEVEL_UP_OBJECT_STATE_MOVE;
    object.m_Time = 0.0f;
    CloseHelp();
    // The decided object's light goes out, and the other objects' panels hide.
    // The last panel to hide is hidden once, after the switch.
    mobj::MobjHandle* last;
    switch (m_SelectIndex) {
    case LEVEL_UP_SELECT_HP:
        ChangeLight(*m_Lights[LEVEL_UP_SELECT_HP], "C2_OFF_C1");
        (*m_SelectObjects[LEVEL_UP_SELECT_FP].m_Panel)->hide();
        last = &*m_SelectObjects[LEVEL_UP_SELECT_BP].m_Panel;
        break;
    case LEVEL_UP_SELECT_FP:
        ChangeLight(*m_Lights[LEVEL_UP_SELECT_FP], "C2_OFF_C1");
        (*m_SelectObjects[LEVEL_UP_SELECT_HP].m_Panel)->hide();
        last = &*m_SelectObjects[LEVEL_UP_SELECT_BP].m_Panel;
        break;
    case LEVEL_UP_SELECT_BP:
        ChangeLight(*m_Lights[LEVEL_UP_SELECT_BP], "C2_OFF_C1");
        (*m_SelectObjects[LEVEL_UP_SELECT_HP].m_Panel)->hide();
        last = &*m_SelectObjects[LEVEL_UP_SELECT_FP].m_Panel;
        break;
    default:
        goto done;
    }
    (*last)->hide();
done:
    g_BattleWork->m_StageData->changeSubRenderParams("default", 500.0f);
    unit::RunEvent(unit::g_WinScript.getAs<res::ResScript>(), "btl_win_deside_panel_callback", 0,
                   "btl_win_deside_panel_callback", 0);
}

/** Whether the curtain has closed. */
bool UILevelUp::isEntryCloseEnd() {
    return FindStageObject("curtain_b")->m_Mobj.get()->isAnimeEnd(0);
}

/** Whether the curtain has opened. */
bool UILevelUp::isEntryOpenEnd() {
    return FindStageObject("curtain_b")->m_Mobj.get()->isAnimeEnd(0);
}

/** Once the layouts are loaded, finds the stage's panels and hides everything. */
void UILevelUp::setup() {
    if (!m_Layout->isReady()) {
        return;
    }
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        if (!m_SelectObjects[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Layout->createLocator("Lct_FP");
    m_Layout->createLocator("Lct_BP");
    m_Layout->createLocator("Lct_HP");
    m_Layout->createLocator("Lct_Select");
    m_Layout->hide();
    m_Layout->changeAnime("Result_LvUp_Layout_Spotlight_Out", 1, 0, 0.0f);
    m_Layout->setAnimeFrame(20.0f, 1);
    m_Layout->setAnimeSpeed(0.0f, 1);
    m_Trans->hide();
    *m_SelectObjects[LEVEL_UP_SELECT_HP].m_Panel = FindMobj("lvup_panel_hp");
    *m_SelectObjects[LEVEL_UP_SELECT_FP].m_Panel = FindMobj("lvup_panel_fp");
    *m_SelectObjects[LEVEL_UP_SELECT_BP].m_Panel = FindMobj("lvup_panel_bp");
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        m_SelectObjects[i].m_Layer->hide();
        m_SelectObjects[i].m_Panel->get()->hide();
        m_SelectObjects[i].m_Layer->createLocator("Block_1");
        m_SelectObjects[i].m_Layer->hideLocator("Block_1");
    }
    m_Ready = true;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UILevelUp::getType() {
    return GetStaticType();
}

/** The sound of a level-up stat object landing (the script's _lvup_object_decide_bound). */
void PlayLevelUpObjectBound() {
    snd::se::Play("", "SE_MOBJ_CMN_Floor_Float", snd::Fade(0.0f), 0.0f, 1.0f);
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
