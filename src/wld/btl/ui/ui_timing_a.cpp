// The timed button press display (unit wld/btl/ui/ui_timing_a).

#include "wld/btl/ui/ui_timing_a.h"

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** The BattleWork::m_BattleFlags bit of the action-command master's practice (no script name). */
static const u32 BATTLEFLAG_AC_MASTER = 0x200000;

/** Where the button sits relative to the target (UITIMINGA_OFFSET_POS_X, _Y of the battle data). */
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

UITimingA::~UITimingA() {}

/** Loads the button. */
void UITimingA::entry() {
    if (isEntried()) {
        return;
    }
    m_State = UITIMINGA_STATE_NONE;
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

/** Frees the display. */
void UITimingA::release() {
    if (!isEntried()) {
        return;
    }
    UIBase::release();
    m_Button = nullptr;
    m_ButtonBase = nullptr;
    m_Base = nullptr;
}

/**
 * Lights the button after a successful press (longer during the first lessons), and hides it when the display
 * closes.
 */
void UITimingA::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == UITIMINGA_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        switch (ac->m_Timer) {
        case 99:
            m_ResultCount = ac->m_ResultCountAC;
            break;
        case 100:
            if (!(ac->m_TimingFlags & ac::AC_TIMING_FLAG_PUSH_END) && m_GlowTimer > 0.0f) {
                m_GlowTimer -= pouch::g_PouchData->fieldTimeStep;
            }
            if (ac->m_ResultAC == 3 && m_ResultCount != ac->m_ResultCountAC) {
                m_GlowTimer = g_BattleWork->m_BattleFlags & (BATTLEFLAG_LECTURE_JUMP | BATTLEFLAG_LECTURE_FREE)
                                  ? 32.0f
                                  : 16.0f;
                m_ResultCount = ac->m_ResultCountAC;
            }
            break;
        }
    } else if (m_State == UITIMINGA_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = UITIMINGA_STATE_NONE;
        }
    }
}

/** Draws the button over the target, down when it should be pressed. */
void UITimingA::draw() {
    if (m_State == UITIMINGA_STATE_SHOWN || m_State == UITIMINGA_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_DispFlags & AC_DISP_FLAG_OFF) {
                m_Position = math::Vec3(0.0f, -10000.0f, 0.0f);
            } else {
                m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                if (ac->m_TargetPositionSet) {
                    math::Vec3 pos = GetScreenPosition(math::Vec3(ac->m_TargetPositions[0]._v) * g_DispScale);
                    f32 x = pos.get_x() + s_OffsetPosX;
                    f32 y = pos.get_y() + s_OffsetPosY;
                    m_Button->show();
                    m_ButtonBase->m_Position = math::Vec3(x, y, 0.0f);
                    m_ButtonBase->show();
                }
                if (ac->m_TimingFlags & ac::AC_TIMING_FLAG_PUSH_PRETRG) {
                    m_Button->changeAnime("AC_Parts_Key_PressMotion", 2, 0, 0.0f);
                } else if (ac->m_TimingFlags & ac::AC_TIMING_FLAG_PUSH_TRG) {
                    m_Pressed = true;
                    m_Button->changeAnime("AC_Parts_Key_1Push", 1, 0, 0.0f);
                    m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                } else {
                    m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    if (m_Pressed) {
                        m_Button->changeAnime("AC_Parts_Key_ReleaseMotion", 2, 0, 0.0f);
                    } else {
                        m_Button->deleteAnime(2);
                    }
                }
                if (m_GlowTimer > 0.0f &&
                    (ac->m_TimingFlags & (ac::AC_TIMING_FLAG_PUSH_TRG | ac::AC_TIMING_FLAG_PUSH_PRETRG))) {
                    m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                } else {
                    m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                }
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UITimingA::show() {}

/** Hides the display. */
void UITimingA::hide() {
    m_Base->hide();
    m_Button->hide();
    m_ButtonBase->hide();
}

/** Shows the display for a new action command. */
void UITimingA::start() {
    if (!(g_BattleWork->m_AC->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Button->setAnimeFrame(0.0f, 0);
        m_Button->setAnimeSpeed(0.0f, 0);
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) && g_BattleWork->m_ACMasterMode == 0x20) {
            m_Button->setAnimeFrame(1.0f, 0);
        }
        m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
        m_Base->clearFollow(m_Button);
        m_Base->clearFollow(m_ButtonBase);
        m_Button->hide();
        m_ButtonBase->hide();
        m_ButtonBase->setFollow("Lct_Key", m_Button, false);
        m_GlowTimer = 0.0f;
        m_Pressed = false;
        m_ResultCount = 0;
    }
    m_State = UITIMINGA_STATE_SHOWN;
}

/** Once the layouts are loaded, hides them, creates their locators and reads the display offset. */
void UITimingA::setup() {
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
const UIType* UITimingA::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

/** Ends the acrobat command with `result`. */
static inline s32 EndAcrobat(ACWork* ac, s32 result) {
    ac->m_AcrobatResult = result;
    ac->m_AcrobatResultAcrobat = result;
    ac->m_AcrobatActive = false;
    return 1;
}

/** A frame of a Stylish move: watches for the button and ends the command with its result. */
s32 BattleAcrobatMain() {
    BattleWork* work = g_BattleWork;
    ACWork* ac = work->m_AC;
    unit::BTLUNIT* unit = work->getUnit(ac->m_AcrobatUnit);
    f32 last = ac->m_AcrobatFrame;
    ac->m_AcrobatFrame = last + pouch::g_PouchData->fieldTimeStep;
    if (unit == nullptr || (unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        return EndAcrobat(ac, 1);
    }
    // The timing tutor marks the window, four frames early.
    f32 frame = static_cast<f32>(static_cast<s32>(ac->m_AcrobatFrame));
    if (static_cast<f32>(ac->m_AcrobatStart) + -4.0f <= frame && frame <= static_cast<f32>(ac->m_AcrobatEnd) + -4.0f &&
        ((work->m_BadgeEquippedFlags & BATTLE_BADGE_TIMING_OSHIEERU) ||
         (work->m_BattleFlags & ui::BATTLEFLAG_AC_MASTER))) {
        math::Vec3 pos = unit->m_Position;
        f32 y = pos.get_y() + static_cast<f32>(unit->m_Height + 5);
        f32 x = pos.get_x() + 15.0f;
        ui::UIAcrobat* mark = work->m_UIManager->getUI<ui::UIAcrobat>();
        mark->m_Show = true;
        mark->m_MarkPosition = math::Vec3(x, y, pos.get_z());
    }
    // On the first frame, a press in the frames before the start is too early.
    if (last == 0.0f) {
        s32 count = ac->m_AcrobatNgFrame;
        if (count >= 1) {
            const u32* trigger = g_BtlPads[0].m_Trigger;
            for (u64 i = 0; i < static_cast<u64>(count); i++, trigger++) {
                if ((*trigger >> 8) & 1) {
                    return EndAcrobat(ac, -1);
                }
            }
        }
    }
    s32 now = static_cast<s32>(ac->m_AcrobatFrame);
    if (!((g_BtlPads[0].m_Trigger[0] >> 8) & 1)) {
        if (now < ac->m_AcrobatFrameMax) {
            return 0;
        }
        ac->m_AcrobatResult = 1;
        ac->m_AcrobatActive = false;
        return 1;
    }
    if (now < ac->m_AcrobatStart) {
        return EndAcrobat(ac, -1);
    }
    if (ac->m_AcrobatEnd < now) {
        return EndAcrobat(ac, -2);
    }
    return EndAcrobat(ac, 2);
}

}  // namespace btl
}  // namespace wld
