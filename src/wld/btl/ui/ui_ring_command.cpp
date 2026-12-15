// The ring of commands (unit wld/btl/ui/ui_ring_command, 0x71007cb49c).

#include <cstring>

#include "gfx/ui_gray_scale_component.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

// The half axes of the ring's ellipse (RING_COMMAND_WIDTH, _HEIGHT of the battle data; entry reads
// them; 0x7100ee2900, 0x7100ee2904).
static f32 s_RingWidth;
static f32 s_RingHeight;

// The angle of each place on the ring, by the number of buttons (degrees from the front,
// 0x7100d34f84).
static const f32 s_RingAngles[RING_COMMAND_BUTTON_MAX + 1][RING_COMMAND_BUTTON_MAX] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},       // FIXME: main's first two words are -0.0
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 240.0f, 120.0f, 0.0f, 0.0f},
    {0.0f, 270.0f, 180.0f, 90.0f, 0.0f},
    {0.0f, 270.0f, 203.0f, 157.0f, 90.0f},
};

// The angle of place `slot` of a ring of `num` buttons in radians; `full` gives 2 pi for the
// front, the end of a turn through the back.
static inline f32 GetSlotAngle(s32 num, s32 slot) {
    return (s_RingAngles[num][slot] * 3.1415927f) / 180.0f;
}
static inline f32 GetSlotAngleFull(s32 num, s32 slot) {
    f32 angle = s_RingAngles[num][slot];
    return angle == 0.0f ? 6.2831855f : (angle * 3.1415927f) / 180.0f;
}

// Where the battle position `world` is on the screen, in the UI's units from the centre; the
// centre when it is not in view.
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 pos;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(1920.0f * screen.get_x() * 0.5f);
        pos.set_y(1080.0f * screen.get_y() * 0.5f);
    }
    return pos;
}

// The frames a step of the ring takes (a sixth or a fifth of the status blink time).
static inline s32 GetStepFrames(s32 div) {
    return pouch::g_PouchData->statusBlinkTime / div;
}

// Places `button` at `angle` (radians, 0 at the front) on the ring around its center, and gives
// its depth on the ring.
// FAKE: always_inline, as the game has it inlined at each placement.
__attribute__((always_inline)) static inline void PlaceOnRing(UIRingCommand* ring, UIRingCommand::Button& button, f32 angle) {
    ring->getRingCenter(&button.m_Position);
    f32 a = 4.712389f - angle;
    f32 x = s_RingWidth * nn::util::CosEst(a);
    f32 y = s_RingHeight * nn::util::SinEst(a);
    button.m_Depth = (s_RingHeight + y) / (s_RingHeight + s_RingHeight);
    button.m_Position = math::Vec3(button.m_Position.get_x() + x, button.m_Position.get_y() + y, y);
}

// Stops one of the HP balloons' loops.
static inline void StopLoop(snd::Handle& handle) {
    if (handle.isValid()) {
        snd::se::Stop(handle, snd::Fade(0.0f));
        handle.clear();
    }
}

// The icon of a ring entry's ICON_ID_* (the button's layer read in each arm).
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

// Gives a button its default pose (channel 1) and stops its blend.
static inline void SetDefault(UILayer* layer) {
    layer->changeAnime("Btn_Main_Default", 1, 0, 0.0f);
    layer->setAnimeFrame(0.0f, 1);
    layer->setAnimeSpeed(0.0f, 1);
}

// The same for a ring button, its layer read at each call.
static inline void SetDefault(UIRingCommand::Button& button) {
    button.m_Layer->changeAnime("Btn_Main_Default", 1, 0, 0.0f);
    button.m_Layer->setAnimeFrame(0.0f, 1);
    button.m_Layer->setAnimeSpeed(0.0f, 1);
}

UIRingCommand::~UIRingCommand() {}

const UIType* UIRingCommand::getType() {
    return GetStaticType();
}

// 0x71007cb4e0
void UIRingCommand::entry() {
    m_State = RING_COMMAND_STATE_NONE;
    // FIXME: main clears the 0x123 bytes from m_Cursor to m_Unused (the address is taken before
    // m_Unused's store: main stores it after the memset's arguments).
    void* cursor = &m_Cursor;
    m_Unused = 0;
    std::memset(cursor, 0, 0x123);
    s_RingWidth = sac::GetParam("RING_COMMAND_WIDTH");
    s_RingHeight = sac::GetParam("RING_COMMAND_HEIGHT");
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
    // FAKE: (docs/FAKES.md) the last button is written out, its position set before m_TextSet. The
    // zero and (1, 1, 1) constants live across all the buttons; with the last zero store earlier, the
    // zero's live range is the shorter one, so greedy gives the (1, 1, 1) q0 first, as main has.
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

// 0x71007cc228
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

// 0x71007cc2f8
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

// Shows the HP balloon `panel` over `unit` when its HP is 1 to 5 (and below its maximum): its
// texts are written once (`textSet` for HP 1 and HP 5). Gives whether the unit is at 1 HP
// (`danger`) or at 2 to 5 (`pinch`), and false for both when it hides the balloon.
// FAKE: always_inline, as the game has it inlined at both panels.
__attribute__((always_inline)) static inline bool ShowPinchPanel(UILayer* panel, unit::BTLUNIT* unit, bool* textSet, bool* danger,
                                  bool* pinch) {
    s32 hp = unit->m_Hp;
    if (hp < 1 || hp > 5 || hp >= unit->m_MaxHp) {
        return false;
    }
    if (hp == 1) {
        *danger = true;
        panel->changeAnime("Balloon_CautionHP_HP1on", 1, 0, 0.0f);
        if (!textSet[0]) {
            textSet[0] = true;
            panel->setText("Battle_Caution_HP1", "Txt_HP1", 0x20000, 1.0f);
            panel->setText("Battle_Caution_HP1", "Txt_HP1_Shadow", 0x20000, 1.0f);
        }
    } else {
        *pinch = true;
        panel->changeAnime("Balloon_CautionHP_HP5on", 1, 0, 0.0f);
        if (!textSet[1]) {
            textSet[1] = true;
            panel->setText("Battle_Caution_HP5", "Txt_HP5", 0x20000, 1.0f);
            panel->setText("Battle_Caution_HP5", "Txt_HP5_Shadow", 0x20000, 1.0f);
        }
    }
    f32 x = unit->m_HomePosition.get_x();
    f32 side = x < -120.0f ? -128.0f : 128.0f;
    math::Vec3 screen = GetScreenPosition(unit->m_HomePosition * g_DispScale);
    panel->m_Position = math::Vec3(side + screen.get_x(), screen.get_y() + 36.0f, -60.0f);
    panel->changeAnime("Balloon_CautionHP_In", 0, 0, 0.0f);
    panel->show();
    return true;
}

// 0x71007cc364
void UIRingCommand::draw() {
    UIBase::draw();
    if (m_State != RING_COMMAND_STATE_OPEN && m_State != RING_COMMAND_STATE_CLOSE) {
        return;
    }

    // The cursor of the class menu of the unit acting (Mario's unless the partner acts).
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
    CommandCursor* cursor = attacker != nullptr && attacker->m_KindId != unit::KIND_ID_MARIO
                                ? &wp->m_Command->m_PartyActClass
                                : &wp->m_Command->m_MarioActClass;
    s32 num = cursor->m_Num;
    if (num > 0) {
        // The buttons from the back of the ring to the front.
        f32 depth[6];
        s32 order[8];
        for (s32 i = 0; i < num; i++) {
            order[i] = i;
            depth[i] = m_Buttons[i].m_Position.get_y();
        }
        for (s32 i = 0; i < num - 1; i++) {
            for (s32 j = i + 1; j < num; j++) {
                if (depth[j] < depth[i]) {
                    f32 d = depth[i];
                    s32 o = order[i];
                    depth[i] = depth[j];
                    depth[j] = d;
                    order[i] = order[j];
                    order[j] = o;
                }
            }
        }
        for (s32 i = 0; i < num; i++) {
            s32 index = order[i];
            if (!(m_ButtonFlags[index] & RING_BUTTON_FLAG_DRAW)) {
                continue;
            }
            Button& button = m_Buttons[index];
            f32 z = index != cursor->m_Index ? (f32)i * -3.0f + 0.0f : 0.0f;
            button.m_Layer->m_Position =
                math::Vec3(button.m_Position.get_x(), button.m_Position.get_y(), z);
            button.m_Layer->m_Scale = button.m_Scale;
            button.m_Layer->show();
            if (!button.m_TextSet) {
                button.m_TextSet = true;
                button.m_Layer->setText(m_Items[index].m_Layout, "Txt_Action", 0x20000, 1.0f);
                button.m_Layer->setText("Battle_Btn_Main_11", "Txt_Monoshiri", 0x20000, 1.0f);
            }
            // The icon turns gray for an entry that is not enabled.
            if (base::Model* model = button.m_Layer->getModel()) {
                if (gfx::UiGrayScaleComponent* gray = gfx::FindComponent<gfx::UiGrayScaleComponent>(model->getObj())) {
                    gray->setMaterialRate("Mt_Icon", m_Items[index].m_Enable ? 0.0f : 1.0f);
                }
            }
        }
        num = cursor->m_Num;
    }

    // The partner change button between Mario and the partner.
    if (!(wp->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1)) {
        unit::BTLUNIT* mario = wp->getMario();
        unit::BTLUNIT* party = wp->getParty();
        if (party == nullptr) {
            m_ChangeButton->hide();
        } else {
            math::Vec3 marioScreen = GetScreenPosition(mario->m_Position * g_DispScale);
            math::Vec3 partyScreen = GetScreenPosition(party->m_Position * g_DispScale);
            f32 x = (marioScreen.get_x() + partyScreen.get_x()) * 0.5f;
            f32 y = marioScreen.get_y();
            bool shown = m_ChangeButton->isShow();
            if (m_State == RING_COMMAND_STATE_CLOSE) {
                if (shown) {
                    m_ChangeButton->m_Position = math::Vec3(x, y + -50.0f, 0.0f);
                    if (std::strcmp(m_ChangeButton->getAnimeName(1), "Action_XY_Xon") == 0) {
                        m_ChangeButton->changeAnime("Action_XY_Xout", 0, 0, 0.0f);
                    } else {
                        m_ChangeButton->changeAnime("Action_XY_Yout", 0, 0, 0.0f);
                    }
                    m_ChangeButton->show();
                }
            } else {
                if (shown) {
                    if (std::strcmp(m_ChangeButton->getAnimeName(1), "Action_XY_Xon") == 0 &&
                        std::strcmp(m_ChangeButton->getAnimeName(0), "Action_XY_Xout") != 0) {
                        m_ChangeButton->changeAnime("Action_XY_XtoY", 1, 0, 0.0f);
                    } else if (std::strcmp(m_ChangeButton->getAnimeName(1), "Action_XY_XtoY") != 0 ||
                               m_ChangeButton->isAnimeLooped(1)) {
                        m_ChangeButton->changeAnime("Action_XY_Yon", 1, 0, 0.0f);
                    }
                }
                bool canChange = wp->m_Command->checkChangePositionEnable();
                m_ChangeButton->m_Position = math::Vec3(x, y + -50.0f, 0.0f);
                if (canChange) {
                    m_ChangeButton->changeAnime("Action_XY_Yin", 0, 0, 0.0f);
                    m_ChangeButton->show();
                } else {
                    m_ChangeButton->changeAnime("Action_XY_Yout", 0, 0, 0.0f);
                    m_ChangeButton->hide();
                }
            }
        }
    } else {
        m_ChangeButton->hide();
    }

    // The HP balloons and their loops.
    if (wp->m_BattleFlags2 & BATTLEFLAG2_HIDE_PINCH) {
        m_PinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        m_PinchPanel->hide();
        m_PartyPinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
        m_PartyPinchPanel->hide();
        StopLoop(m_DangerSe);
        StopLoop(m_PinchSe);
        return;
    }
    bool danger = false;
    bool pinch = false;
    if (!ShowPinchPanel(m_PinchPanel, wp->getMario(), &m_PinchTextSet[0], &danger, &pinch)) {
        m_PinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
    }
    unit::BTLUNIT* party = wp->getParty();
    if (party == nullptr || !ShowPinchPanel(m_PartyPinchPanel, party, &m_PinchTextSet[2], &danger, &pinch)) {
        m_PartyPinchPanel->changeAnime("Balloon_CautionHP_Out", 0, 0, 0.0f);
    }
    if (danger) {
        if (!m_DangerSe.isValid()) {
            m_DangerSe = snd::se::Play("danager", "SE_BTL_SYS_Danger_lp", snd::Fade(0.0f), 0.0f, 1.0f, 0x10001, 0);
        }
    } else {
        StopLoop(m_DangerSe);
    }
    if (pinch) {
        if (!m_PinchSe.isValid()) {
            m_PinchSe = snd::se::Play("danager", "SE_BTL_SYS_Pinch_lp", snd::Fade(0.0f), 0.0f, 1.0f, 0x10001, 0);
        }
    } else {
        StopLoop(m_PinchSe);
    }
}

// 0x71007cd27c
void UIRingCommand::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

// 0x71007cd290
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

// 0x71007cd380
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
            // The index moves on before the last button's exit (main keeps the sum for the wrap test).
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

// 0x71007cd9c4
void UIRingCommand::updateOpen() {
    CommandCursor* cursor = m_Cursor;
    CommandWork* command = g_BattleWork->m_Command;
    switch (m_OpenState) {
    case RING_COMMAND_OPEN_IN:
    case RING_COMMAND_OPEN_TURN: {
        // The ring stands once every button is in its place.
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
        // The ring turns one place when the cursor moved.
        command->m_RingTurning = true;
        s32 step = m_Cursor->m_Index - m_PrevIndex;
        s32 state;
        if (step == 1 || step == 1 - m_Cursor->m_Num) {
            state = RING_BUTTON_STATE_LEFT;
        } else if (step == -1 || step == m_Cursor->m_Num - 1) {
            state = RING_BUTTON_STATE_RIGHT;
        } else {
            break;
        }
        m_OpenState = RING_COMMAND_OPEN_TURN;
        command->m_RingTurning = false;
        m_PrevIndex = m_Cursor->m_Index;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            s32 slot = m_ButtonSlot[i];
            m_ButtonState[i] = state;
            m_ButtonTimer[i] = 0.0f;
            m_ButtonPrevSlot[i] = slot;
            if (state == RING_BUTTON_STATE_LEFT) {
                m_ButtonSlot[i] = slot == 0 ? cursor->m_Num - 1 : slot - 1;
            } else {
                m_ButtonSlot[i] = slot + 1 == cursor->m_Num ? 0 : slot + 1;
            }
            UILayer* layer = m_Buttons[i].m_Layer;
            layer->changeAnime(m_Items[i].m_Enable ? "Btn_Main_Enable" : "Btn_Main_Disable", 3, 0, 0.0f);
            SetDefault(layer);
            layer->show();
        }
        break;
    }
    case RING_COMMAND_OPEN_BACK:
        m_OpenState = RING_COMMAND_OPEN_STAND;
        command->m_RingTurning = true;
        break;
    }

    m_Moved = 0;
    s32 num = cursor->m_Num;
    f32 timeStep = pouch::g_PouchData->fieldTimeStep;
    for (s32 i = 0; i < num; i++) {
        Button& button = m_Buttons[i];
        UILayer* layer = button.m_Layer;
        switch (m_ButtonState[i]) {
        case RING_BUTTON_STATE_WAIT:
            m_ButtonTimer[i] -= timeStep;
            if (m_ButtonTimer[i] <= 0.0f) {
                layer->show();
                layer->changeAnime("Btn_Main_In", 0, 1, 0.0f);
                layer->changeAnime("Btn_Main_Default", 1, 1, 0.0f);
                layer->setAnimeFrame(0.0f, 1);
                layer->setAnimeSpeed(0.0f, 1);
                m_ButtonState[i] = RING_BUTTON_STATE_IN;
                m_ButtonTimer[i] = 0.0f;
            }
            break;
        case RING_BUTTON_STATE_IN: {
            // Turns in from the front to its place.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW;
            f32 angle = m_ButtonTimer[i] * (12.0f / (f32)pouch::g_PouchData->statusBlinkTime) + 0.0f;
            f32 target = GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]);
            if (target < angle) {
                angle = target;
            }
            PlaceOnRing(this, button, angle);
            if (i == cursor->m_Index) {
                m_ButtonFlags[i] |= RING_BUTTON_FLAG_FRONT;
            }
            if (target <= angle && (f32)GetStepFrames(6) <= m_ButtonTimer[i]) {
                if (i == cursor->m_Index) {
                    layer->changeAnime("Btn_Main_Select", 1, 1, 0.0f);
                    layer->showLocator("Txt_Action");
                } else {
                    SetDefault(layer);
                }
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
                m_ButtonTimer[i] -= pouch::g_PouchData->fieldTimeStep;
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            break;
        }
        case RING_BUTTON_STATE_PLACED:
            PlaceOnRing(this, button, -GetSlotAngle(num, m_ButtonSlot[i]) + 0.0f);
            if (i == cursor->m_Index) {
                m_ButtonFlags[i] |= RING_BUTTON_FLAG_FRONT;
            }
            break;
        case RING_BUTTON_STATE_LEFT:
        case RING_BUTTON_STATE_RIGHT: {
            // Turns one place; placed once past the next place.
            f32 angle;
            bool arrived;
            f32 speed = 12.0f / (f32)pouch::g_PouchData->statusBlinkTime;
            if (m_ButtonState[i] == RING_BUTTON_STATE_LEFT) {
                f32 target = GetSlotAngleFull(num, m_ButtonSlot[i]);
                angle = GetSlotAngle(num, m_ButtonPrevSlot[i]) + m_ButtonTimer[i] * speed;
                arrived = target <= angle;
            } else {
                f32 target = GetSlotAngle(num, m_ButtonSlot[i]);
                angle = GetSlotAngleFull(num, m_ButtonPrevSlot[i]) + m_ButtonTimer[i] * -speed;
                arrived = angle <= target;
            }
            if (arrived) {
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
                m_ButtonTimer[i] -= timeStep;
                if (i == cursor->m_Index) {
                    layer->changeAnime("Btn_Main_Select", 1, 0, 0.0f);
                } else {
                    SetDefault(layer);
                }
            }
            PlaceOnRing(this, button, angle);
            m_ButtonFlags[i] &= ~RING_BUTTON_FLAG_FRONT;
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            break;
        }
        case RING_BUTTON_STATE_BACK: {
            // Back from the moved locator to the front of the ring.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            math::Vec3 center(0.0f, 0.0f, 0.0f);
            getRingCenter(&center);
            f32 x = s_RingWidth * nn::util::CosEst(4.712389f) + center.get_x();
            f32 y = s_RingHeight * nn::util::SinEst(4.712389f);
            s32 frames = GetStepFrames(5);
            button.m_Position.set_x(
                IntplValue(button.m_Position.get_x(), x, 4, (s32)m_ButtonTimer[i], frames, false));
            button.m_Position.set_y(
                IntplValue(button.m_Position.get_y(), center.get_y() + y, 4, (s32)m_ButtonTimer[i], frames, false));
            button.m_Depth = (s_RingHeight + y) / (s_RingHeight + s_RingHeight);
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            if (12.0f < m_ButtonTimer[i] && layer->isAnimeLooped(0)) {
                if (std::strcmp(layer->getAnimeName(0), "Btn_Main_Iconoff_Move_Cancel") == 0) {
                    layer->showLocator("Txt_Action");
                }
                layer->changeAnime("Btn_Main_In", 0, 0, 0.0f);
                layer->setAnimeFrame(0.0f, 0);
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
            }
            break;
        }
        case RING_BUTTON_STATE_GROW: {
            // Grows back at its place.
            m_ButtonFlags[i] = (m_ButtonFlags[i] & ~(RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT)) |
                               RING_BUTTON_FLAG_DRAW;
            PlaceOnRing(this, button, -GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]) + 0.0f);
            f32 scale = m_ButtonTimer[i] * 0.1f + 0.0f;
            if (1.0f <= scale) {
                scale = 1.0f;
                m_ButtonState[i] = RING_BUTTON_STATE_PLACED;
            }
            button.m_Scale = math::Vec3(scale, scale, scale);
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            break;
        }
        }
        // A button at rest fades with its depth on the ring.
        if (std::strcmp(layer->getAnimeName(1), "Btn_Main_Default") == 0) {
            layer->setAnimeFrame(button.m_Depth * 100.0f, 1);
            layer->setAnimeSpeed(0.0f, 1);
        }
        num = cursor->m_Num;
    }
}

// 0x71007cec54
void UIRingCommand::updateClose() {
    CommandCursor* cursor = m_Cursor;
    CommandWork* command = g_BattleWork->m_Command;
    m_Moved = 0;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        Button& button = m_Buttons[i];
        switch (m_ButtonState[i]) {
        case 0: {
            // Flies to the moved locator, then waits there.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            math::Vec3 moved = m_Layout->getLocatorWorldPos("Lct_Btn_Main_Moved");
            s32 frames = GetStepFrames(5);
            button.m_Position.set_x(
                IntplValue(button.m_Position.get_x(), moved.get_x(), 4, (s32)m_ButtonTimer[i], frames, false));
            button.m_Position.set_y(
                IntplValue(button.m_Position.get_y(), moved.get_y(), 4, (s32)m_ButtonTimer[i], frames, false));
            if (3.0f <= m_ButtonTimer[i]) {
                m_Moved = 1;
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            if ((f32)GetStepFrames(5) < m_ButtonTimer[i]) {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
                m_ButtonState[i] = 1;
            } else {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
            }
            break;
        }
        case 1:
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            m_Moved = 1;
            break;
        case 2: {
            // At the moved locator at once.
            m_ButtonFlags[i] |= RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT;
            button.m_Position = m_Layout->getLocatorWorldPos("Lct_Btn_Main_Moved");
            if (3.0f <= m_ButtonTimer[i]) {
                m_Moved = 1;
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            if ((f32)GetStepFrames(5) < m_ButtonTimer[i]) {
                if (command->m_State == COMMAND_STATE_MONOSIRI_SELECT || command->m_State == COMMAND_STATE_MONOSIRI_LIST) {
                    button.m_Layer->hideLocator("Txt_Action");
                    button.m_Layer->showLocator("Txt_Monoshiri");
                }
                m_ButtonState[i] = 1;
            }
            break;
        }
        case 10: {
            // Shrinks away at its place.
            m_ButtonFlags[i] = (m_ButtonFlags[i] & ~(RING_BUTTON_FLAG_DRAW | RING_BUTTON_FLAG_FRONT)) |
                               RING_BUTTON_FLAG_DRAW;
            PlaceOnRing(this, button, -GetSlotAngle(cursor->m_Num, m_ButtonSlot[i]) + 0.0f);
            f32 scale = m_ButtonTimer[i] * -0.1f + 1.0f;
            if (scale <= 0.0f) {
                m_ButtonState[i] = 11;
            }
            button.m_Scale = math::Vec3(scale, scale, scale);
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            break;
        }
        case 11:
            m_ButtonFlags[i] &= ~RING_BUTTON_FLAG_DRAW;
            if (button.m_Layer->isShow()) {
                button.m_Layer->hide();
            }
            break;
        }
    }
}

// 0x71007cf2d4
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
        m_ButtonState[i] = -1;
    }
    m_State = RING_COMMAND_STATE_CLOSE;
}

// 0x71007cf438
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
            m_ButtonState[index] = 1;
            if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Out2") == 0) {
                button.m_Layer->changeAnime("Btn_Main_In2", 0, 1, 0.0f);
            } else if (std::strcmp(button.m_Layer->getAnimeName(0), "Btn_Main_Out2_Iconoff") == 0) {
                button.m_Layer->changeAnime("Btn_Main_Iconoff_Move", 0, 1, 0.0f);
            }
        } else {
            m_ButtonState[index] = 11;
        }
        button.m_Layer->show();
        button.m_TextSet = false;
    }
    m_State = RING_COMMAND_STATE_CLOSE;
}

// The button of the cursor after the ring's turn: plays its out animation (its icon off when
// `iconOff`).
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
    // FAKE: branch weight and a barrier in one arm (docs/FAKES.md): main picks the name with a
    // branch after the vtable load. The call through the member pointer loads the callee before
    // the arguments are evaluated.
    (layer->*&UILayer::changeAnime)(
        __builtin_expect_with_probability(iconOff, 1, 0.6) ? ({ FAKE_BARRIER(); "Btn_Main_Out2_Iconoff"; }) : "Btn_Main_Out2", 0, 1, 0.0f);
}

// 0x71007cf59c
void UIRingCommand::end(s32 mode, s32 wait) {
    if (m_State == RING_COMMAND_STATE_NONE || m_State == RING_COMMAND_STATE_END) {
        return;
    }
    // FAKE: branch weight (docs/FAKES.md): main falls into the cursor-out arm.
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
    // Written out (not StopLoop): each Fade temporary keeps its own stack slot, as in main.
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

// 0x71007cf7c0
void UIRingCommand::endKeepPinch(s32 mode, s32 wait) {
    if (m_State == RING_COMMAND_STATE_NONE || m_State == RING_COMMAND_STATE_END) {
        return;
    }
    // FAKE: branch weight (docs/FAKES.md): main falls into the cursor-out arm.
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

// 0x71007cf914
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

// 0x71007cfa00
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

// 0x71007cfcf0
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
            bool behind = attacker->m_KindId == unit::KIND_ID_MARIO ? marioPos.get_x() < partyPos.get_x()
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
