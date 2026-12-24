// The guard and counter button display, and the frame of the command menu's tattle list, whose code follows it in
// the original.

#include "wld/btl/ui/ui_guard.h"

#include <cstring>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/command.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** Where the button sits relative to the player (UITIMINGA_OFFSET_POS_X, _Y of the battle data). */
static f32 s_OffsetPosX = -150.0f;
static f32 s_OffsetPosY = 100.0f;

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

UIGuard::~UIGuard() {}

/** Loads the button. */
void UIGuard::entry() {
    if (isEntried()) {
        return;
    }
    m_State = UIGUARD_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_ButtonBase = new UILayer(m_Manager);
    addChild(m_ButtonBase);
    m_ButtonBase->load("buttonBase", "ui/battle", "AC_Key_Base");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

/** Frees the button. */
void UIGuard::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/**
 * Keeps the button lit for 20 frames after a good guard or Superguard, and hides it when the display closes.
 */
void UIGuard::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == UIGUARD_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (!(ac->m_GuardFlags & ac::AC_TIMING_FLAG_PUSH_END) && m_GlowTimer > 0.0f) {
            m_GlowTimer -= pouch::g_PouchData->fieldTimeStep;
        }
        switch (ac->m_ResultACDefence) {
        case ac::DFACRESULT_SUCCESS:
            if (ac->m_GuardLectureMode || ac->m_GuardButtonMode) {
                m_GlowTimer = 20.0f;
            }
            break;
        case ac::DFACRESULT_COUNTER:
            if (ac->m_CounterLectureMode || ac->m_CounterButtonMode) {
                m_GlowTimer = 20.0f;
            }
            break;
        }
    } else if (m_State == UIGUARD_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = UIGUARD_STATE_NONE;
        }
    }
}

/** Places the button beside the player and shows whether it is pressed. */
void UIGuard::drawButton(ACWork* ac) {
    if (ac->m_GuardLectureMode || ac->m_GuardButtonMode) {
        m_Button->setAnimeFrame(0.0f, 0);
    } else {
        m_Button->setAnimeFrame(1.0f, 0);
    }
    // Beside the partner's place when there is a partner, at Mario otherwise.
    f32 x = -140.0f;
    f32 y = 0.0f;
    f32 z = 5.0f;
    if (g_BattleWork->getParty() == nullptr) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        x = mario->m_Position.get_x();
        y = mario->m_Position.get_y();
        z = mario->m_Position.get_z();
    }
    math::Vec3 screen = GetScreenPosition(math::Vec3(x, y, z) * g_DispScale);
    math::Vec3 pos(screen.get_x() + s_OffsetPosX, screen.get_y() + s_OffsetPosY, 0.0f);
    m_Button->m_Position = pos;
    m_Button->show();
    m_ButtonBase->m_Position = pos;
    m_ButtonBase->show();
    if ((ac->m_GuardFlags & ac::AC_TIMING_FLAG_PUSH_PRETRG) || m_GlowTimer > 0.0f) {
        m_Button->changeAnime("AC_Parts_Key_PressMotion", 1, 0, 0.0f);
    } else {
        m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
    }
    if (m_GlowTimer > 0.0f) {
        m_Button->changeAnime("AC_Parts_Key_Glow", 2, 0, 0.0f);
    } else {
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 2, 0, 0.0f);
    }
}

/** Draws the button while the player is being taught to guard or asked to; otherwise hides it. */
void UIGuard::draw() {
    if (m_State == UIGUARD_STATE_SHOWN || m_State == UIGUARD_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (!ac->m_GuardLectureMode && !ac->m_GuardButtonMode && !ac->m_CounterLectureMode &&
            !ac->m_CounterButtonMode) {
            m_GlowTimer = 0.0f;
            m_Button->changeAnime("AC_Parts_Key_Glow_Off", 2, 0, 0.0f);
            m_Button->hide();
            m_ButtonBase->hide();
            m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            ac->m_GuardFlags &= ~(ac::AC_TIMING_FLAG_PUSH_TRG | ac::AC_TIMING_FLAG_PUSH_PRETRG |
                                  ac::AC_TIMING_FLAG_PUSH_END);
        } else {
            drawButton(ac);
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIGuard::show() {}

/** Hides the button. */
void UIGuard::hide() {
    m_Base->hide();
    m_Button->hide();
    m_ButtonBase->hide();
}

/** Shows the display. */
void UIGuard::start() {
    m_Position = math::Vec3();
    m_Base->m_Position = math::Vec3();
    m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
    m_Base->show();
    m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Button->setAnimeFrame(0.0f, 0);
    m_Button->setAnimeSpeed(0.0f, 0);
    m_Base->clearFollow(m_Button);
    m_Base->clearFollow(m_ButtonBase);
    m_Button->hide();
    m_ButtonBase->hide();
    m_ButtonBase->setFollow("Lct_Key", m_Button, false);
    m_Pressed = false;
    m_State = UIGUARD_STATE_SHOWN;
}

/** Once the layouts are loaded, hides them, creates their locators and reads the display offset. */
void UIGuard::setup() {
    if (m_Base->isReady() && m_Button->isReady() && m_ButtonBase->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->hide();
        m_Button->hide();
        m_ButtonBase->hide();
        m_ButtonBase->createLocator("Lct_Key");
        s_OffsetPosX = data::GetParamData("UITIMINGA_OFFSET_POS_X", 0)->m_Value;
        s_OffsetPosY = data::GetParamData("UITIMINGA_OFFSET_POS_Y", 0)->m_Value;
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIGuard::getType() {
    return GetStaticType();
}

}  // namespace ui

namespace {

/** The keys of the first pad pressed this frame. */
inline u32 PadTrigger() {
    return g_BtlPads[0].m_Trigger[0];
}
/** The keys of the first pad pressed or repeating this frame. */
inline u32 PadRepeat() {
    return g_BtlPads[0].m_Repeat[0];
}

/** The keys that move the list's cursor: the stick or the directional buttons. */
const u32 PAD_KEY_UP = BTLPAD_STICK_UP | BTLPAD_PAD_UP;
const u32 PAD_KEY_DOWN = BTLPAD_STICK_DOWN | BTLPAD_PAD_DOWN;

/** The disabled button under the cursor of an open list plays its push. */
inline void PushDisabledButtons(ui::UICommandList* list) {
    switch (list->m_State) {
    case ui::COMMAND_LIST_STATE_NONE:
    case ui::COMMAND_LIST_STATE_OUT:
    case ui::COMMAND_LIST_STATE_END:
        return;
    }
    ui::UICommandListEntries* entries = list->m_Entries;
    for (s64 i = 0; i < entries->m_Num && i < ui::COMMAND_LIST_BUTTON_MAX; i++) {
        if (std::strcmp(list->m_Buttons[i].m_Layout->getAnimeName(1), "Btn_Sub_DisableSelect") == 0) {
            list->m_Buttons[i].m_Layout->changeAnime("Btn_Sub_DisablePush", 2, 1, 0.0f);
        }
    }
}

/** Plays the key assignment window's closing if it is shown. */
inline void EndKeyAssign(ui::UIKeyAssign* keyAssign) {
    if (keyAssign->m_State == ui::KEY_ASSIGN_STATE_SHOWN) {
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_Off", 1, 0, 0.0f);
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
        keyAssign->m_State = ui::KEY_ASSIGN_STATE_END;
    }
}

}  // namespace

/**
 * The tattle list: the cursor moves (wrapping round at the ends), A picks the unit to tattle (an entry not
 * tattled yet gives its command error), B goes back to the ring.
 */
bool CommandWork::mainMonosiriList() {
    if (m_EventStarted != 0) {
        m_RestoreCursor = 0;
        m_EventStarted = 0;
    }
    CommandWork* command = g_BattleWork->m_Command;
    if (command->m_EventStarted == 0 && !command->m_InputReady) {
        return false;
    }
    CommandCursor* cursor = &m_SpecialCursor;
    s32 index = cursor->m_Index;
    if (PadTrigger() & BTLPAD_A) {
        if (m_MonosiriList[index].m_Enable) {
            snd::se::Play("", "SE_BTL_SYS_Enemmy_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            m_MonosiriId = m_MonosiriList[cursor->m_Index].m_Id;
            m_State = COMMAND_STATE_DECIDED;
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(1);
            g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(1, 1);
            EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
            m_EventStarted = 1;
            m_Flags &= ~COMMAND_FLAG_MONOSIRI_LIST;
            return true;
        }
        snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        m_EventStarted = 0;
        if (m_MonosiriList[cursor->m_Index].m_Disable != 0) {
            PushDisabledButtons(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
            m_State = COMMAND_STATE_MONOSIRI_ERROR_OPEN;
            m_CmdError = m_MonosiriList[cursor->m_Index].m_Disable;
            return true;
        }
        return false;
    }
    s32 num = cursor->m_Num;
    if (index < num - 1) {
        if (PadRepeat() & PAD_KEY_DOWN) {
            cursor->m_Index = index + 1;
            if (num >= 2) {
                snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_DOWN) {
        cursor->m_Index = 0;
        if (num >= 2) {
            snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return false;
    }
    if (index > 0) {
        if (PadRepeat() & PAD_KEY_UP) {
            cursor->m_Index = index - 1;
            if (num >= 2) {
                snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_UP) {
        cursor->m_Index = num - 1;
        if (num >= 2) {
            snd::se::Play("", "SE_BTL_SYS_Enemy_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return false;
    }
    if (PadTrigger() & BTLPAD_B) {
        snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
        m_State = COMMAND_STATE_RING_REOPEN;
        m_Flags &= ~COMMAND_FLAG_MONOSIRI_LIST;
        return true;
    }
    if (startAudienceAttack()) {
        m_EventStarted = 1;
        closeOperationListAndRing();
    }
    return false;
}

}  // namespace btl
}  // namespace wld
