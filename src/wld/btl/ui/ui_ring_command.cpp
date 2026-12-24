// The ring of commands.

#include <cstring>

#include "gfx/ui_gray_scale_component.h"
#include "math/interp.h"
#include "math/math.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/event.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** The half axes of the ring's ellipse (RING_COMMAND_WIDTH, _HEIGHT of the battle data; entry reads them). */
static f32 s_RingWidth = 180.0f;
static f32 s_RingHeight = 101.25f;

/** The angle of each place on the ring of 3, 4 and 5 buttons (degrees from the front, the front last). */
static const f32 s_RingAngles[3][RING_COMMAND_BUTTON_MAX] = {
    {240.0f, 120.0f, 0.0f, 0.0f, 0.0f},
    {270.0f, 180.0f, 90.0f, 0.0f, 0.0f},
    {270.0f, 203.0f, 157.0f, 90.0f, 0.0f},
};

/** The angle of place `slot` of a ring of `num` buttons in radians. */
static inline f32 GetSlotAngle(s32 num, s32 slot) {
    return (s_RingAngles[num - 3][slot] * 3.1415927f) / 180.0f;
}

/**
 * Where the battle position `world` is on the screen, in the UI's units from the centre; the centre when it
 * is not in view.
 */
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 pos;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(1920.0f * screen.get_x() * 0.5f);
        pos.set_y(1080.0f * screen.get_y() * 0.5f);
    }
    return pos;
}

/** The frames a step of the ring takes (a sixth or a fifth of the status blink time). */
static inline s32 GetStepFrames(s32 div) {
    return pouch::g_PouchData->statusBlinkTime / div;
}

/**
 * Places `button` at `angle` (radians, 0 at the front) on the ring around its center, and gives its depth on
 * the ring.
 */
// FAKE: always_inline, as the game has it inlined at each placement.
__attribute__((always_inline)) static inline void PlaceOnRing(UIRingCommand* ring, UIRingCommand::Button& button, f32 angle) {
    ring->getRingCenter(&button.m_Position);
    // FAKE: nodebug: a debug record of `x` would change the registers of the product.
    __attribute__((nodebug)) f32 x = s_RingWidth * math::CosRad(4.712389f - angle);
    f32 y = s_RingHeight * math::SinRad(4.712389f - angle);
    button.m_Position = math::Vec3(button.m_Position.get_x() + x, button.m_Position.get_y() + y, y);
    button.m_Depth = (s_RingHeight + y) / (s_RingHeight + s_RingHeight);
}

/** Places `button` at `angle` on the ring, as PlaceOnRing does; updateOpen's copy. */
// FAKE: a second PlaceOnRing that sets the depth before the position, the order the original has in updateOpen;
// always_inline, as the game has it inlined at each placement.
__attribute__((always_inline)) static inline void PlaceOnRingOpen(UIRingCommand* ring, UIRingCommand::Button& button, f32 angle) {
    ring->getRingCenter(&button.m_Position);
    // FAKE: nodebug: a debug record of `x` would change the registers of the product.
    __attribute__((nodebug)) f32 x = s_RingWidth * math::CosRad(4.712389f - angle);
    f32 y = s_RingHeight * math::SinRad(4.712389f - angle);
    button.m_Depth = (s_RingHeight + y) / (s_RingHeight + s_RingHeight);
    button.m_Position = math::Vec3(button.m_Position.get_x() + x, button.m_Position.get_y() + y, y);
}

/** Stops one of the HP balloons' loops. */
static inline void StopLoop(snd::Handle& handle) {
    if (handle.isValid()) {
        snd::se::Stop(handle, snd::Fade(0.0f));
        handle.clear();
    }
}

/** The icon of a ring entry's ICON_ID_* (the button's layer read in each arm). */
static inline void SetIconAnime(UIRingCommand::Button& button, const char* icon) {
    if (std::strcmp(icon, "ICON_ID_BATTLE_JUMP") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Boots1", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_JUMP_LV2") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Boots2", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_JUMP_LV3") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Boots3", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_HAMMER") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Hammer1", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_HAMMER_LV2") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Hammer2", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_HAMMER_LV3") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Hammer3", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_ITEM") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Item", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_SAC") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_SpSkill", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_SAKUSEN") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Tactics", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_WAZA") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_PartySkill", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_GUARD") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Guard", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_SUPER_GUARD") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_SuperGuard", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_PARTY_CHANGE") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_PartyChange", 2, 0, 0.0f);
    } else if (std::strcmp(icon, "ICON_ID_BATTLE_END") == 0) {
        button.m_Layer->changeAnime("Btn_Main_Icon_Cancel", 2, 0, 0.0f);
    } else {
        button.m_Layer->changeAnime("Btn_Main_Icon_Tactics", 2, 0, 0.0f);
    }
}

/** Gives the button layout `layer` its default pose (channel 1) and stops its blend. */
static inline void SetDefault(UILayer* layer) {
    layer->changeAnime("Btn_Main_Default", 1, 0, 0.0f);
    layer->setAnimeFrame(0.0f, 1);
    layer->setAnimeSpeed(0.0f, 1);
}

/** Gives `button` its default pose (channel 1) and stops its blend. */
static inline void SetDefault(UIRingCommand::Button& button) {
    button.m_Layer->changeAnime("Btn_Main_Default", 1, 0, 0.0f);
    button.m_Layer->setAnimeFrame(0.0f, 1);
    button.m_Layer->setAnimeSpeed(0.0f, 1);
}

UIRingCommand::~UIRingCommand() {}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIRingCommand::getType() {
    return GetStaticType();
}

/** Makes the ring: its layout, buttons and HP warnings. */
void UIRingCommand::entry() {
    m_State = RING_COMMAND_STATE_NONE;
    // Clears everything from m_Cursor to m_Unused at once.
    // FAKE: the address is taken before m_Unused's store, as in the original.
    void* cursor = &m_Cursor;
    m_Unused = 0;
    std::memset(cursor, 0, 0x123);
    s_RingWidth = sac::GetParam("RING_COMMAND_WIDTH");
    s_RingHeight = sac::GetParam("RING_COMMAND_HEIGHT");
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
        m_Buttons[i].m_TextSet = false;
    }
    m_PinchTextSet[0] = false;
    m_PinchTextSet[1] = false;
    m_PinchTextSet[2] = false;
    m_PinchTextSet[3] = false;

    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX - 1; i++) {
        Button& button = m_Buttons[i];
        button.m_Layer = nullptr;
        button.m_Depth = 0.0f;
        button.m_Text[0] = 0;
        button.m_TextSet = false;
        button.m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        button.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        button.m_Layer = new UILayer(m_Manager);
        addChild(button.m_Layer);
        button.m_Layer->load("base", "ui/battle", "Btn_Main");
    }
    // FAKE: the last button is written out, its position set before m_TextSet: that decides the registers of the
    // constants used for all buttons.
    {
        Button& button = m_Buttons[RING_COMMAND_BUTTON_MAX - 1];
        button.m_Layer = nullptr;
        button.m_Depth = 0.0f;
        button.m_Text[0] = 0;
        button.m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        button.m_TextSet = false;
        button.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        button.m_Layer = new UILayer(m_Manager);
        addChild(button.m_Layer);
        button.m_Layer->load("base", "ui/battle", "Btn_Main");
    }
    m_ChangeButton = new UILayer(m_Manager);
    addChild(m_ChangeButton);
    m_ChangeButton->load("changeButton", "ui/battle", "Action_XY");
    m_PinchPanel = new UILayer(m_Manager);
    addChild(m_PinchPanel);
    m_PinchPanel->load("pinchPanel", "ui/battle", "Balloon_CautionHP");
    m_PartyPinchPanel = new UILayer(m_Manager);
    addChild(m_PartyPinchPanel);
    m_PartyPinchPanel->load("pinchPanel", "ui/battle", "Balloon_CautionHP");
    UIBase::entry();
}

/** Frees the ring. */
void UIRingCommand::release() {
    m_CenterShiftSet = false;
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layer = nullptr;
    }
    m_ChangeButton = nullptr;
    m_PinchPanel = nullptr;
    m_PartyPinchPanel = nullptr;
}

/** A frame of the ring as it opens, turns or closes. */
void UIRingCommand::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == RING_COMMAND_STATE_OPEN) {
        updateOpen();
    } else if (m_State == RING_COMMAND_STATE_CLOSE) {
        updateClose();
    }
}

/** The component that draws `model` in grey, or null. */
// The gray scale component of a button's model.
// FAKE: a function of its own keeps getCurrentObj's empty test apart from the search (as in UICommandList::draw).
static gfx::UiGrayScaleComponent* FindGrayScale(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<gfx::UiGrayScaleComponent>(model);
}

/** The partner change button between Mario and the partner. */
static void DrawChangeButton(UIRingCommand* ui) {
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr) {
        math::Vec3 marioScreen = GetScreenPosition(mario->m_Position * g_DispScale);
        math::Vec3 partyScreen = GetScreenPosition(party->m_Position * g_DispScale);
        f32 x = ((marioScreen + partyScreen) * 0.5f).get_x();
        f32 y = marioScreen.get_y();
        if (ui->m_State == RING_COMMAND_STATE_CLOSE) {
            if (ui->m_ChangeButton->isShow()) {
                ui->m_ChangeButton->m_Position.Set(x, y + -50.0f, 0.0f);
                if (std::strcmp(ui->m_ChangeButton->getAnimeName(1), "Action_XY_Xon") == 0) {
                    ui->m_ChangeButton->changeAnime("Action_XY_Xout", 0, 0, 0.0f);
                } else {
                    ui->m_ChangeButton->changeAnime("Action_XY_Yout", 0, 0, 0.0f);
                }
                ui->m_ChangeButton->show();
            }
        } else {
            if (ui->m_ChangeButton->isShow()) {
                if (std::strcmp(ui->m_ChangeButton->getAnimeName(1), "Action_XY_Xon") == 0 &&
                    std::strcmp(ui->m_ChangeButton->getAnimeName(0), "Action_XY_Xout") != 0) {
                    ui->m_ChangeButton->changeAnime("Action_XY_XtoY", 1, 0, 0.0f);
                } else if (std::strcmp(ui->m_ChangeButton->getAnimeName(1), "Action_XY_XtoY") != 0) {
                    ui->m_ChangeButton->changeAnime("Action_XY_Yon", 1, 0, 0.0f);
                } else if (ui->m_ChangeButton->isAnimeLooped(1)) {
                    ui->m_ChangeButton->changeAnime("Action_XY_Yon", 1, 0, 0.0f);
                }
            }
            bool canChange = g_BattleWork->m_Command->checkChangePositionEnable();
            ui->m_ChangeButton->m_Position.Set(x, y + -50.0f, 0.0f);
            if (!canChange) {
                ui->m_ChangeButton->changeAnime("Action_XY_Yout", 0, 0, 0.0f);
                ui->m_ChangeButton->hide();
            } else {
                ui->m_ChangeButton->changeAnime("Action_XY_Yin", 0, 0, 0.0f);
                ui->m_ChangeButton->show();
            }
        }
    }
}

/** The text (once) and the gray scale of a button's icon. */
// Sets the face of button `index` of the ring.
// FAKE: not static: draw then has it inlined late, which keeps the ring loop's early end in one place.
void SetButtonFace(UIRingCommand* ui, UIRingCommand::Button& button, s32 index) {
    if (!button.m_TextSet) {
        button.m_TextSet = true;
        button.m_Layer->setText(ui->m_Items[index].m_Layout, "Txt_Action", TEXT_FLAG_BLACK, 1.0f);
        button.m_Layer->setText("Battle_Btn_Main_11", "Txt_Monoshiri", TEXT_FLAG_BLACK, 1.0f);
    }
    // The icon turns gray for an entry that is not enabled.
    if (button.m_Layer->m_ModelCreated) {
        gfx::models::DefaultObj* model = button.m_Layer->m_Model->getCurrentObj();
        bool enable = ui->m_Items[index].m_Enable;
        if (gfx::UiGrayScaleComponent* gray = FindGrayScale(model)) {
            gray->setMaterialRate("Mt_Icon", enable ? 0.0f : 1.0f);
        }
    }
}

/** UIRingCommand::draw's body after its state test. */
// Draws the ring's buttons.
// FAKE: not static: draw then has it inlined late, which gives its loops the original's counters.
void DrawRing(UIRingCommand* ui) {
    // The cursor of the class menu of the unit acting (Mario's unless the partner acts).
    CommandWork* command = g_BattleWork->m_Command;
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    CommandCursor* cursor = attacker != nullptr && attacker->m_KindId != UNITKIND_MARIO
                                ? &command->m_PartyActClass
                                : &command->m_MarioActClass;
    // The buttons from the back of the ring to the front.
    s32 order[6];
    f32 depth[6];
    for (s32 i = 0; i < cursor->m_Num; i++) {
        order[i] = i;
        depth[i] = ui->m_Buttons[i].m_Position.get_y();
    }
    for (s32 i = 0; i < cursor->m_Num - 1; i++) {
        for (s32 j = i + 1; j < cursor->m_Num; j++) {
            if (depth[i] > depth[j]) {
                f32 d = depth[i];
                s32 o = order[i];
                depth[i] = depth[j];
                depth[j] = d;
                order[i] = order[j];
                order[j] = o;
            }
        }
    }
    for (s32 i = 0; i < cursor->m_Num; i++) {
        s32 index = order[i];
        UIRingCommand::Button& button = ui->m_Buttons[index];
        if (!(ui->m_ButtonFlags[index] & RING_BUTTON_FLAG_DRAW)) {
            continue;
        }
        button.m_Layer->m_Position._v =
            nn::util::neon::VectorSetLanes(button.m_Position.get_x(), button.m_Position.get_y(),
                                           index != cursor->m_Index ? (f32)i * -3.0f + 0.0f : 0.0f);
        button.m_Layer->m_Scale = button.m_Scale;
        button.m_Layer->show();
        SetButtonFace(ui, button, index);
    }

    // The partner change button between Mario and the partner.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1) {
        ui->m_ChangeButton->hide();
    } else {
        DrawChangeButton(ui);
    }

    // The HP balloons and their loops.
    if (!(g_BattleWork->m_BattleFlags2 & BATTLE_FLAG2_NO_PINCH_DANGER)) {
        bool danger = false;
        bool pinch = false;
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        // FAKE: without it getMario's empty path gets its own copy of the test below.
        __builtin_assume(mario != nullptr);
        s32 hp = mario->m_Hp;
        if (hp >= 1 && hp < mario->m_MaxHp && hp <= 5) {
            if (hp == 1) {
                ui->m_PinchPanel->changeAnime("Balloon_CautionHP_HP1on", 1, 0, 0.0f);
                if (!ui->m_PinchTextSet[0]) {
                    ui->m_PinchTextSet[0] = true;
                    ui->m_PinchPanel->setText("Battle_Caution_HP1", "Txt_HP1", TEXT_FLAG_BLACK, 1.0f);
                    ui->m_PinchPanel->setText("Battle_Caution_HP1", "Txt_HP1_Shadow", TEXT_FLAG_BLACK, 1.0f);
                }
            } else {
                ui->m_PinchPanel->changeAnime("Balloon_CautionHP_HP5on", 1, 0, 0.0f);
                if (!ui->m_PinchTextSet[1]) {
                    ui->m_PinchTextSet[1] = true;
                    ui->m_PinchPanel->setText("Battle_Caution_HP5", "Txt_HP5", TEXT_FLAG_BLACK, 1.0f);
                    ui->m_PinchPanel->setText("Battle_Caution_HP5", "Txt_HP5_Shadow", TEXT_FLAG_BLACK, 1.0f);
                }
            }
            // Set after the texts, so each arm above ends in its own calls.
            danger = hp == 1;
            pinch = hp != 1;
            f32 side = mario->m_HomePosition.get_x() < -120.0f ? -128.0f : 128.0f;
            math::Vec3 pos = GetScreenPosition(mario->m_HomePosition * g_DispScale);
            f32 y = pos.get_y();
            pos.set_x(side + pos.get_x());
            pos.set_y(y + 36.0f);
            pos.set_z(-60.0f);
            ui->m_PinchPanel->m_Position.Set(pos.get_x(), pos.get_y(), pos.get_z());
            ui->m_PinchPanel->changeAnime("Balloon_CautionHP_In", 0, 0, 0.0f);
            ui->m_PinchPanel->show();
        } else {
            ui->m_PinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        }
        unit::BTLUNIT* party = g_BattleWork->getParty();
        if (party != nullptr && party->m_Hp >= 1 && party->m_Hp < party->m_MaxHp && party->m_Hp <= 5) {
            if (party->m_Hp == 1) {
                danger = true;
                ui->m_PartyPinchPanel->changeAnime("Balloon_CautionHP_HP1on", 1, 0, 0.0f);
                if (!ui->m_PinchTextSet[2]) {
                    ui->m_PinchTextSet[2] = true;
                    ui->m_PartyPinchPanel->setText("Battle_Caution_HP1", "Txt_HP1", TEXT_FLAG_BLACK, 1.0f);
                    ui->m_PartyPinchPanel->setText("Battle_Caution_HP1", "Txt_HP1_Shadow", TEXT_FLAG_BLACK, 1.0f);
                }
            } else {
                pinch = true;
                ui->m_PartyPinchPanel->changeAnime("Balloon_CautionHP_HP5on", 1, 0, 0.0f);
                if (!ui->m_PinchTextSet[3]) {
                    ui->m_PinchTextSet[3] = true;
                    ui->m_PartyPinchPanel->setText("Battle_Caution_HP5", "Txt_HP5", TEXT_FLAG_BLACK, 1.0f);
                    ui->m_PartyPinchPanel->setText("Battle_Caution_HP5", "Txt_HP5_Shadow", TEXT_FLAG_BLACK, 1.0f);
                }
            }
            f32 side = party->m_HomePosition.get_x() < -120.0f ? -128.0f : 128.0f;
            math::Vec3 pos = GetScreenPosition(party->m_HomePosition * g_DispScale);
            f32 y = pos.get_y();
            pos.set_x(side + pos.get_x());
            pos.set_y(y + 36.0f);
            pos.set_z(-60.0f);
            ui->m_PartyPinchPanel->m_Position.Set(pos.get_x(), pos.get_y(), pos.get_z());
            ui->m_PartyPinchPanel->changeAnime("Balloon_CautionHP_In", 0, 0, 0.0f);
            ui->m_PartyPinchPanel->show();
        } else {
            ui->m_PartyPinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        }
        if (danger) {
            if (!ui->m_DangerSe.isValid()) {
                ui->m_DangerSe = snd::se::Play("danager", "SE_BTL_SYS_Danger_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else {
            if (ui->m_DangerSe.isValid()) {
                snd::se::Stop(ui->m_DangerSe, snd::Fade(0.0f));
                ui->m_DangerSe.clear();
            }
        }
        if (pinch) {
            if (!ui->m_PinchSe.isValid()) {
                ui->m_PinchSe = snd::se::Play("danager", "SE_BTL_SYS_Pinch_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else {
            if (ui->m_PinchSe.isValid()) {
                snd::se::Stop(ui->m_PinchSe, snd::Fade(0.0f));
                ui->m_PinchSe.clear();
            }
        }
    } else {
        ui->m_PinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        ui->m_PinchPanel->hide();
        ui->m_PartyPinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        ui->m_PartyPinchPanel->hide();
        if (ui->m_DangerSe.isValid()) {
            snd::se::Stop(ui->m_DangerSe, snd::Fade(0.0f));
            ui->m_DangerSe.clear();
        }
        if (ui->m_PinchSe.isValid()) {
            snd::se::Stop(ui->m_PinchSe, snd::Fade(0.0f));
            ui->m_PinchSe.clear();
        }
    }
}

/** Draws the ring while it opens, is open or closes. */
void UIRingCommand::draw() {
    UIBase::draw();
    if (m_State != RING_COMMAND_STATE_OPEN && m_State != RING_COMMAND_STATE_CLOSE) {
        return;
    }

    DrawRing(this);
}

/** Shows the ring's layout. */
void UIRingCommand::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

/** Hides the ring with its buttons and HP warnings. */
void UIRingCommand::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layer->hide();
    }
    m_ChangeButton->hide();
    m_ChangeButton->deleteAnime(0);
    m_PinchPanel->hide();
    m_PinchPanel->deleteAnime(0);
    m_PartyPinchPanel->hide();
    m_PartyPinchPanel->deleteAnime(0);
}

/** Opens the ring of `items` with the cursor `cursor`. */
void UIRingCommand::open(CommandCursor* cursor, CommandRingItem* items, s32 mode) {
    CommandWork* command = g_BattleWork->m_Command;
    bool back = mode & 1;
    m_Cursor = cursor;
    m_Items = items;
    if (!back) {
        // The buttons come in one after the other from the one after the cursor.
        m_OpenState = RING_COMMAND_OPEN_IN;
        command->m_RingTurning = false;
        m_PrevIndex = cursor->m_Index;
        s32 index = cursor->m_Index;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            index = index + 1 < cursor->m_Num ? index + 1 : 0;
            m_ButtonState[index] = RING_BUTTON_STATE_WAIT;
            // The step is read before the slot is stored.
            s32 step = GetStepFrames(6);
            m_ButtonSlot[index] = i;
            m_ButtonFlags[index] = 0;
            m_ButtonTimer[index] = (f32)((step * i) / 2);
        }
    } else {
        // The ring comes back from a list: the cursor's button from the moved locator, the others
        // grow back in place.
        m_OpenState = RING_COMMAND_OPEN_BACK;
        command->m_RingTurning = false;
        m_PrevIndex = cursor->m_Index;
        s32 index = cursor->m_Index;
        for (s32 i = -1; i + 1 < cursor->m_Num; i++) {
            m_ButtonState[index] = index == cursor->m_Index ? RING_BUTTON_STATE_BACK : RING_BUTTON_STATE_GROW;
            m_ButtonTimer[index] = 0.0f;
            m_ButtonSlot[index] = i + cursor->m_Num;
            if (m_ButtonSlot[index] >= cursor->m_Num) {
                m_ButtonSlot[index] -= cursor->m_Num;
            }
            // The index moves on before the last button's exit; the wrap test uses it again.
            m_ButtonFlags[index++] = 0;
            if (i + 2 >= cursor->m_Num) {
                break;
            }
            if (index >= cursor->m_Num) {
                index = 0;
            }
        }
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->hideLocator("Num_Audience");
    m_Layout->show();
    for (s32 i = 0; i < cursor->m_Num; i++) {
        Button& button = m_Buttons[i];
        SetIconAnime(button, m_Items[i].m_Icon);
        if (!back) {
            button.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
            button.m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        } else if (i == cursor->m_Index) {
            button.m_Layer->changeAnime("Btn_Main_Select", 1, 0, 0.0f);
            if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_In2_Iconoff") == 0 ||
                std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Iconoff_Move") == 0) {
                button.m_Layer->changeAnime("Btn_Main_Iconoff_Move_Cancel", 0, 0, 0.0f);
            } else {
                button.m_Layer->changeAnime("Btn_Main_Move_Cancel", 0, 0, 0.0f);
            }
        } else {
            SetDefault(button);
            button.m_Layer->changeAnime("Btn_Main_In", 0, 0, 0.0f);
        }
        if (m_Items[i].m_Enable) {
            button.m_Layer->changeAnime("Btn_Main_Enable", 3, 0, 0.0f);
        } else {
            button.m_Layer->changeAnime("Btn_Main_Disable", 3, 0, 0.0f);
        }
        button.m_TextSet = false;
    }
    if (!back) {
        m_ChangeButton->hide();
        m_PinchPanel->hide();
        m_PartyPinchPanel->hide();
    }
    m_State = RING_COMMAND_STATE_OPEN;
    updateOpen();
}

/** The frame of the ring while it opens and turns. */
void UIRingCommand::updateOpen() {
    CommandCursor* cursor = m_Cursor;
    CommandWork* command = g_BattleWork->m_Command;
    switch (m_OpenState) {
    case RING_COMMAND_OPEN_IN: {
        s32 placed = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            if (m_ButtonState[i] == RING_BUTTON_STATE_PLACED) {
                placed++;
            }
        }
        if (placed == cursor->m_Num) {
            m_OpenState = RING_COMMAND_OPEN_STAND;
        }
        break;
    }
    case RING_COMMAND_OPEN_STAND: {
        command->m_RingTurning = true;
        s32 step = m_Cursor->m_Index - m_PrevIndex;
        if (step == 1 || step == 1 - m_Cursor->m_Num) {
            m_OpenState = RING_COMMAND_OPEN_TURN;
            command->m_RingTurning = false;
            m_PrevIndex = m_Cursor->m_Index;
            for (s32 i = 0; i < cursor->m_Num; i++) {
                s32 slot = m_ButtonSlot[i];
                m_ButtonState[i] = RING_BUTTON_STATE_LEFT;
                m_ButtonTimer[i] = 0.0f;
                m_ButtonPrevSlot[i] = slot;
                m_ButtonSlot[i] = slot - 1;
                if (slot == 0) {
                    m_ButtonSlot[i] = cursor->m_Num - 1;
                }
                CommandRingItem& item = m_Items[i];
                // FAKE: called through the member pointer: m_Layer is loaded before m_Enable.
                (m_Buttons[i].m_Layer->*&UILayer::changeAnime)(
                    item.m_Enable ? "Btn_Main_Enable" : "Btn_Main_Disable", 3, 0, 0.0f);
                SetDefault(m_Buttons[i]);
                m_Buttons[i].m_Layer->show();
            }
        } else if (step == -1 || step == m_Cursor->m_Num - 1) {
            m_OpenState = RING_COMMAND_OPEN_TURN;
            command->m_RingTurning = false;
            m_PrevIndex = m_Cursor->m_Index;
            for (s32 i = 0; i < cursor->m_Num; i++) {
                s32 slot = m_ButtonSlot[i];
                m_ButtonState[i] = RING_BUTTON_STATE_RIGHT;
                m_ButtonTimer[i] = 0.0f;
                m_ButtonPrevSlot[i] = slot;
                m_ButtonSlot[i] = slot + 1;
                if (m_ButtonSlot[i] == cursor->m_Num) {
                    m_ButtonSlot[i] = 0;
                }
                CommandRingItem& item = m_Items[i];
                // FAKE: called through the member pointer: m_Layer is loaded before m_Enable.
                (m_Buttons[i].m_Layer->*&UILayer::changeAnime)(
                    item.m_Enable ? "Btn_Main_Enable" : "Btn_Main_Disable", 3, 0, 0.0f);
                SetDefault(m_Buttons[i]);
                m_Buttons[i].m_Layer->show();
            }
        }
        break;
    }
    case RING_COMMAND_OPEN_TURN: {
        s32 placed = 0;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            if (m_ButtonState[i] == RING_BUTTON_STATE_PLACED) {
                placed++;
            }
        }
        if (placed == cursor->m_Num) {
            m_OpenState = RING_COMMAND_OPEN_STAND;
        }
        break;
    }
    case RING_COMMAND_OPEN_BACK:
        m_OpenState = RING_COMMAND_OPEN_STAND;
        command->m_RingTurning = true;
        break;
    }
    m_Moved = 0;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        Button& button = m_Buttons[i];
        switch (m_ButtonState[i]) {
        case RING_BUTTON_STATE_WAIT:
            m_ButtonTimer[i] -= GetFieldTimeStep();
            if (m_ButtonTimer[i] <= 0.0f) {
                button.m_Layer->show();
                button.m_Layer->changeAnime("Btn_Main_In", 0, 1, 0.0f);
                button.m_Layer->changeAnime("Btn_Main_Default", 1, 1, 0.0f);
                button.m_Layer->setAnimeFrame(0.0f, 1);
                button.m_Layer->setAnimeSpeed(0.0f, 1);
                m_ButtonState[i] = RING_BUTTON_STATE_IN;
                m_ButtonTimer[i] = 0.0f;
            }
            break;
        case RING_BUTTON_STATE_IN: {
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW;
            f32 deg = s_RingAngles[cursor->m_Num - 3][m_ButtonSlot[i]];
            f32 angle = m_ButtonTimer[i] * (12.0f / (f32)pouch::g_PouchData->statusBlinkTime) + 0.0f;
            f32 target = (deg * 3.1415927f) / 180.0f;
            if (angle >= target) {
                angle = target;
            }
            PlaceOnRingOpen(this, button, angle);
            if (i == cursor->m_Index) {
                m_ButtonFlags[i] |= RING_BUTTON_FLAG_FRONT;
            }
            if (angle >= target && m_ButtonTimer[i] >= (f32)GetStepFrames(6)) {
                if (i == cursor->m_Index) {
                    button.m_Layer->changeAnime("Btn_Main_Select", 1, 1, 0.0f);
                    button.m_Layer->showLocator("Txt_Action");
                } else {
                    SetDefault(button);
                }
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
                m_ButtonTimer[i] -= GetFieldTimeStep();
            }
            m_ButtonTimer[i] += GetFieldTimeStep();
            break;
        }
        case RING_BUTTON_STATE_PLACED:
            PlaceOnRingOpen(this, button, GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]));
            if (i == cursor->m_Index) {
                m_ButtonFlags[i] |= RING_BUTTON_FLAG_FRONT;
            }
            break;
        case RING_BUTTON_STATE_LEFT: {
            const f32* row = s_RingAngles[cursor->m_Num - 3];
            f32 prevDeg = row[m_ButtonPrevSlot[i]];
            f32 slotDeg = row[m_ButtonSlot[i]];
            f32 prevRad = (prevDeg * 3.1415927f) / 180.0f;
            f32 slotRad = (slotDeg * 3.1415927f) / 180.0f;
            f32 target = slotDeg == 0.0f ? 6.2831855f : slotRad;
            f32 angle = prevRad + m_ButtonTimer[i] * (12.0f / (f32)pouch::g_PouchData->statusBlinkTime);
            if (angle >= target) {
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
                m_ButtonTimer[i] -= GetFieldTimeStep();
                if (i == cursor->m_Index) {
                    button.m_Layer->changeAnime("Btn_Main_Select", 1, 0, 0.0f);
                } else {
                    SetDefault(button);
                }
                angle = target;
            }
            PlaceOnRingOpen(this, button, angle);
            m_ButtonFlags[i] &= ~RING_BUTTON_FLAG_FRONT;
            m_ButtonTimer[i] += GetFieldTimeStep();
            break;
        }
        case RING_BUTTON_STATE_RIGHT: {
            const f32* row = s_RingAngles[cursor->m_Num - 3];
            f32 prevDeg = row[m_ButtonPrevSlot[i]];
            f32 slotDeg = row[m_ButtonSlot[i]];
            f32 start = ((prevDeg == 0.0f ? 360.0f : prevDeg) * 3.1415927f) / 180.0f;
            f32 angle = start + m_ButtonTimer[i] * (-12.0f / (f32)pouch::g_PouchData->statusBlinkTime);
            f32 target = (slotDeg * 3.1415927f) / 180.0f;
            if (angle <= target) {
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
                m_ButtonTimer[i] -= GetFieldTimeStep();
                if (i == cursor->m_Index) {
                    button.m_Layer->changeAnime("Btn_Main_Select", 1, 0, 0.0f);
                } else {
                    SetDefault(button);
                }
                angle = target;
            }
            PlaceOnRingOpen(this, button, angle);
            m_ButtonFlags[i] &= ~RING_BUTTON_FLAG_FRONT;
            m_ButtonTimer[i] += GetFieldTimeStep();
            break;
        }
        case RING_BUTTON_STATE_BACK: {
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            math::Vec3 center(0.0f, 0.0f, 0.0f);
            getRingCenter(&center);
            // FAKE: nodebug, so that no debug value ends the product's chain, as in PlaceOnRing.
            __attribute__((nodebug)) f32 x = s_RingWidth * math::CosRad(4.712389f);
            f32 y = s_RingHeight * math::SinRad(4.712389f);
            f32 depth = (s_RingHeight + y) / (s_RingHeight + s_RingHeight);
            f32 targetX = center.get_x() + x;
            f32 targetY = center.get_y() + y;
            button.m_Position.set_x(
                IntplValue(button.m_Position.get_x(), targetX, math::MOVE_TYPE_DECEL, (s32)m_ButtonTimer[i],
                           GetStepFrames(5), false));
            button.m_Position.set_y(
                IntplValue(button.m_Position.get_y(), targetY, math::MOVE_TYPE_DECEL, (s32)m_ButtonTimer[i],
                           GetStepFrames(5), false));
            button.m_Depth = depth;
            m_ButtonTimer[i] += GetFieldTimeStep();
            if (12.0f < m_ButtonTimer[i] && button.m_Layer->isAnimeLooped(0)) {
                if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Iconoff_Move_Cancel") == 0) {
                    button.m_Layer->showLocator("Txt_Action");
                }
                button.m_Layer->changeAnime("Btn_Main_In", 0, 0, 0.0f);
                button.m_Layer->setAnimeFrame(999.0f, 0);
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
            }
            break;
        }
        case RING_BUTTON_STATE_GROW: {
            m_ButtonFlags[i] = (m_ButtonFlags[i] & ~(RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT)) |
                               RING_BUTTON_FLAG_DRAW;
            PlaceOnRing(this, button, GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]));
            f32 scale = m_ButtonTimer[i] * 0.1f + 0.0f;
            if (1.0f <= scale) {
                scale = 1.0f;
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
            }
            button.m_Scale = math::Vec3(scale, scale, 1.0f);
            m_ButtonTimer[i] += GetFieldTimeStep();
            break;
        }
        }
        if (std::strcmp(button.m_Layer->getAnimeName(1), "Btn_Main_Default") == 0) {
            button.m_Layer->setAnimeFrame(button.m_Depth * 100.0f, 1);
            button.m_Layer->setAnimeSpeed(0.0f, 1);
        }
    }
}

/** The frame of the ring while it closes. */
void UIRingCommand::updateClose() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Cursor;
    m_Moved = 0;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        Button& button = m_Buttons[i];
        switch (m_ButtonState[i]) {
        case RING_BUTTON_CLOSE_FLY: {
            // Flies to the moved locator, then waits there.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            math::Vec3 moved = m_Layout->getLocatorWorldPos("Lct_Btn_Main_Moved");
            button.m_Position.set_x(
                IntplValue(button.m_Position.get_x(), moved.get_x(), math::MOVE_TYPE_DECEL, (s32)m_ButtonTimer[i],
                           GetStepFrames(5), false));
            button.m_Position.set_y(
                IntplValue(button.m_Position.get_y(), moved.get_y(), math::MOVE_TYPE_DECEL, (s32)m_ButtonTimer[i],
                           GetStepFrames(5), false));
            if (3.0f <= m_ButtonTimer[i]) {
                m_Moved = 1;
            }
            m_ButtonTimer[i] += GetFieldTimeStep();
            if ((f32)GetStepFrames(5) < m_ButtonTimer[i]) {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
                m_ButtonState[i] = RING_BUTTON_CLOSE_MOVED;
            } else {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
            }
            break;
        }
        case RING_BUTTON_CLOSE_MOVED:
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            m_Moved = 1;
            break;
        case RING_BUTTON_CLOSE_JUMP: {
            // At the moved locator at once.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            button.m_Position = m_Layout->getLocatorWorldPos("Lct_Btn_Main_Moved");
            if (3.0f <= m_ButtonTimer[i]) {
                m_Moved = 1;
            }
            m_ButtonTimer[i] += GetFieldTimeStep();
            if ((f32)GetStepFrames(5) < m_ButtonTimer[i]) {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
                m_ButtonState[i] = RING_BUTTON_CLOSE_MOVED;
            }
            break;
        }
        case RING_BUTTON_CLOSE_SHRINK: {
            // Shrinks away at its place.
            m_ButtonFlags[i] = (m_ButtonFlags[i] & ~(RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT)) |
                               RING_BUTTON_FLAG_DRAW;
            PlaceOnRing(this, button, GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]));
            f32 scale = m_ButtonTimer[i] * -0.1f + 1.0f;
            if (scale <= 0.0f) {
                m_ButtonState[i] = RING_BUTTON_CLOSE_GONE;
            }
            button.m_Scale = math::Vec3(scale, scale, 1.0f);
            m_ButtonTimer[i] += GetFieldTimeStep();
            break;
        }
        case RING_BUTTON_CLOSE_GONE:
            m_ButtonFlags[i] &= ~RING_BUTTON_FLAG_DRAW;
            if (button.m_Layer->isShow()) {
                button.m_Layer->hide();
            }
            break;
        }
    }
}

/** Closes the ring at once (the command menu calls it when it closes the ring). */
void UIRingCommand::close() {
    CommandCursor* cursor = m_Cursor;
    CommandWork* command = g_BattleWork->m_Command;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        Button& button = m_Buttons[i];
        if (i == cursor->m_Index) {
            if (command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Out2_Iconoff") == 0) {
                    button.m_Layer->changeAnime("Btn_Main_In2_Iconoff", 0, 0, 0.0f);
                } else {
                    button.m_Layer->changeAnime("Btn_Main_Iconoff_Move", 0, 0, 0.0f);
                }
            } else {
                button.m_Layer->changeAnime("Btn_Main_Move", 0, 0, 0.0f);
            }
        } else {
            button.m_Layer->changeAnime("Btn_Main_Out", 0, 0, 0.0f);
        }
        button.m_TextSet = false;
        m_ButtonState[i] = RING_BUTTON_CLOSE_NONE;
    }
    m_State = RING_COMMAND_STATE_CLOSE;
}

/** Brings the buttons back in after a list of the ring closed. */
void UIRingCommand::reopen() {
    CommandCursor* cursor = m_Cursor;
    s32 index = cursor->m_Index;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        index = index + 1 < cursor->m_Num ? index + 1 : 0;
        Button& button = m_Buttons[index];
        m_ButtonTimer[index] = 0.0f;
        m_ButtonSlot[index] = i;
        m_ButtonFlags[index] = RING_BUTTON_FLAG_DRAW;
        if (i == cursor->m_Num - 1) {
            m_ButtonState[index] = RING_BUTTON_CLOSE_MOVED;
            if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Out2") == 0) {
                button.m_Layer->changeAnime("Btn_Main_In2", 0, 1, 0.0f);
            } else if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Out2_Iconoff") == 0) {
                button.m_Layer->changeAnime("Btn_Main_Iconoff_Move", 0, 1, 0.0f);
            }
        } else {
            m_ButtonState[index] = RING_BUTTON_CLOSE_GONE;
        }
        button.m_Layer->show();
        button.m_TextSet = false;
    }
    m_State = RING_COMMAND_STATE_CLOSE;
}

/** The button of the cursor after the ring's turn: plays its out animation (its icon off when `iconOff`). */
static inline void PlayCursorOut(UIRingCommand* ring, bool iconOff) {
    CommandCursor* cursor = ring->m_Cursor;
    s32 num = cursor->m_Num;
    if (num <= 0) {
        return;
    }
    s32 index = cursor->m_Index;
    for (s32 i = 0; i < num; i++) {
        index = index + 1 < num ? index + 1 : 0;
    }
    UILayer* layer = ring->m_Buttons[index].m_Layer;
    // FAKE: a branch weight and a barrier in one arm: the original picks the name with a branch. The call through the
    // member pointer looks the function up before the arguments are worked out.
    (layer->*&UILayer::changeAnime)(
        __builtin_expect_with_probability(iconOff, 1, 0.6) ? ({ FAKE_BARRIER(); "Btn_Main_Out2_Iconoff"; }) : "Btn_Main_Out2", 0, 1, 0.0f);
}

/** Closes the ring. */
void UIRingCommand::end(s32 mode, s32 wait) {
    if (m_State == RING_COMMAND_STATE_NONE || m_State == RING_COMMAND_STATE_END) {
        return;
    }
    // FAKE: a branch weight: the cursor-out arm comes first in the original.
    if (__builtin_expect_with_probability((mode & 1) != 0, 1, 0.6)) {
        PlayCursorOut(this, wait & 1);
    } else {
        m_Layout->hide();
        for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
            m_Buttons[i].m_Layer->hide();
        }
    }
    m_ChangeButton->hide();
    m_ChangeButton->deleteAnime(0);
    m_PinchPanel->hide();
    m_PinchPanel->deleteAnime(0);
    m_PartyPinchPanel->hide();
    m_PartyPinchPanel->deleteAnime(0);
    // Written out (not StopLoop): each Fade keeps its own place on the stack, as in the original.
    if (m_DangerSe.isValid()) {
        snd::se::Stop(m_DangerSe, snd::Fade(0.0f));
        m_DangerSe.clear();
    }
    if (m_PinchSe.isValid()) {
        snd::se::Stop(m_PinchSe, snd::Fade(0.0f));
        m_PinchSe.clear();
    }
    m_State = RING_COMMAND_STATE_END;
}

/** Closes the ring but leaves the warnings of low HP and their sounds. */
void UIRingCommand::endKeepPinch(s32 mode, s32 wait) {
    if (m_State == RING_COMMAND_STATE_NONE || m_State == RING_COMMAND_STATE_END) {
        return;
    }
    // FAKE: a branch weight: the cursor-out arm comes first in the original.
    if (__builtin_expect_with_probability((mode & 1) != 0, 1, 0.6)) {
        PlayCursorOut(this, wait & 1);
    } else {
        m_Layout->hide();
        for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
            m_Buttons[i].m_Layer->hide();
        }
    }
    m_ChangeButton->hide();
    m_ChangeButton->deleteAnime(0);
    m_State = RING_COMMAND_STATE_END;
}

/** Hides the warnings of low HP and stops their sounds. */
void UIRingCommand::hidePinch() {
    m_PinchPanel->hide();
    m_PinchPanel->deleteAnime(0);
    m_PartyPinchPanel->hide();
    m_PartyPinchPanel->deleteAnime(0);
    if (m_DangerSe.isValid()) {
        snd::se::Stop(m_DangerSe, snd::Fade(0.0f));
        m_DangerSe.clear();
    }
    if (m_PinchSe.isValid()) {
        snd::se::Stop(m_PinchSe, snd::Fade(0.0f));
        m_PinchSe.clear();
    }
}

/** Once the layouts are loaded, readies the object. */
void UIRingCommand::setup() {
    if (!m_Layout->isReady()) {
        return;
    }
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
        if (!m_Buttons[i].m_Layer->isReady()) {
            return;
        }
    }
    if (!m_ChangeButton->isReady() || !m_PinchPanel->isReady() || !m_PartyPinchPanel->isReady()) {
        return;
    }
    m_Layout->createLocator("Lct_Btn_Main");
    m_Layout->createLocator("Lct_Btn_Main_Back");
    m_Layout->createLocator("Lct_Btn_Main_Moved");
    m_Layout->createLocator("Lct_Btn_Sub1");
    m_Layout->createLocator("Lct_Btn_Sub2");
    m_Layout->createLocator("Lct_Explain");
    m_Layout->createLocator("Num_Audience");
    m_Layout->hide();
    for (s32 i = 0; i < RING_COMMAND_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layer->createLocator("Txt_Action");
        m_Buttons[i].m_Layer->createLocator("Txt_Monoshiri");
        m_Buttons[i].m_Layer->hide();
    }
    m_ChangeButton->hide();
    m_PinchPanel->hide();
    m_PartyPinchPanel->hide();
    m_Ready = true;
}

/** The centre of the ring on the screen, at Mario or the partner. */
void UIRingCommand::getRingCenter(math::Vec3* center) {
    *center = m_Layout->getLocatorWorldPos("Lct_Btn_Main");
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
        m_CenterShiftSet = false;
    }
    // While the battle stands in the audience area and the camera is still, the ring moves by
    // where the camera's point now falls on the screen.
    BattleCamera* camera = g_BattleWork->m_Camera;
    const math::Vec3& speed = camera->m_MoveSpeed;
    f32 speedX = speed.get_x();
    f32 speedY = speed.get_y();
    f32 speedZ = speed.get_z();
    if (camera->m_Mode == 0 && !(std::sqrt(speedX * speedX + speedY * speedY + speedZ * speedZ) > 0.2f) &&
        !m_CenterShiftSet) {
        m_CenterShift._v = ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA)
                                ? math::Vec3(-100.0f, 43.0f, -5.0f)
                                : math::Vec3(-100.0f, 0.0f, -5.0f))._v;
        m_CenterShift = GetScreenPosition(m_CenterShift * g_DispScale);
        m_CenterShiftSet = true;
    }
    math::Vec3 now = GetScreenPosition(math::Vec3(-100.0f, 0.0f, -5.0f) * g_DispScale);
    math::Vec3 shift = now - m_CenterShift;

    // Behind the acting unit when it stands on the other side of its partner.
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* mario = wp->getMario();
    unit::BTLUNIT* party = wp->getParty();
    if (mario != nullptr && party != nullptr) {
        unit::BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
        if (attacker != nullptr) {
            math::Vec3 marioPos = mario->m_Position;
            math::Vec3 partyPos = party->m_Position;
            bool behind = attacker->m_KindId == UNITKIND_MARIO ? marioPos.get_x() < partyPos.get_x()
                                                                    : partyPos.get_x() < marioPos.get_x();
            if (behind) {
                *center = m_Layout->getLocatorWorldPos("Lct_Btn_Main_Back");
            }
        }
    }
    f32 y = center->get_y() + s_RingHeight;
    center->set_x(shift.get_x() + center->get_x());
    center->set_y(shift.get_y() + y);
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
