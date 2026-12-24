// The gauge display of an action command that holds and releases the stick.

#include "wld/btl/ui/ui_gauge_timing.h"

#include <algorithm>

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

// The steps of the command (src/wld/btl/ac/gauge_timing.cpp) that keep the display up for a while and close it.
static const s32 GAUGE_TIMING_STEP_STOP = 1004;
static const s32 GAUGE_TIMING_STEP_CLOSE_WAIT = 1005;

UIGaugeTiming::~UIGaugeTiming() {}

/** Loads the gauges, the star, the stick and the check mark. */
void UIGaugeTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = GAUGE_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_NOKT1");
    m_Gauge2 = new UILayer(m_Manager);
    addChild(m_Gauge2);
    m_Gauge2->load("gauge2", "ui/battle", "AC_Gauge_Longpush");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIGaugeTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/**
 * Readies the display, counts the frames before the stick is shown pushed, and hides it all when its closing
 * animation is over.
 */
void UIGaugeTiming::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == GAUGE_TIMING_STATE_SHOWN) {
        switch (g_BattleWork->m_AC->m_Timer) {
        case AC_STEP_READY:
            m_PressDelay = 15.0f;
            // fall through
        case AC_STEP_START:
        case AC_STEP_WAIT:
        case AC_STEP_HOLD:
        case AC_STEP_JUDGED:
            if (m_PressDelay > 0.0f) {
                m_PressDelay = std::max(m_PressDelay - pouch::g_PouchData->fieldTimeStep, 0.0f);
                if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
                    m_PressDelay = 0.0f;
                }
            }
            break;
        }
    } else if (m_State == GAUGE_TIMING_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = GAUGE_TIMING_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** Draws the gauge at the place it has reached, the stick as it should be held, and the result. */
void UIGaugeTiming::draw() {
    if (m_State == GAUGE_TIMING_STATE_SHOWN || m_State == GAUGE_TIMING_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Params[2] == 1) {
                // While the stick is held the gauge stops at the last value that reached the mark.
                f32 frame = ac->m_StickGauge;
                f32 mark = static_cast<f32>(ac->m_Params[3]);
                if (ac->m_Params[6] > 0 && ac->m_StickHeld) {
                    for (s32 i = 0; i < ac->m_Params[6]; i++) {
                        f32 value = ac->m_StickGaugeLog[AC_STICK_GAUGE_LOG_MAX - 1 - i];
                        if (value >= mark) {
                            frame = value;
                            break;
                        }
                    }
                }
                m_Gauge2->setAnimeFrame(frame, 0);
                if (ac->m_StickGauge >= static_cast<f32>(ac->m_Params[3])) {
                    if (ac->m_StickHeld) {
                        m_Gauge2->setAnimeFrame(100.0f, 0);
                    } else {
                        m_Gauge2->setAnimeFrame(99.0f, 0);
                    }
                } else if (frame > 99.0f) {
                    m_Gauge2->setAnimeFrame(99.0f, 0);
                }
            } else {
                f32 frame = ac->m_StickGauge;
                f32 mark = static_cast<f32>(ac->m_Params[5]) * 0.5f + 50.0f;
                if (ac->m_Params[6] > 0 && ac->m_StickHeld) {
                    for (s32 i = 0; i < ac->m_Params[6]; i++) {
                        f32 value = ac->m_StickGaugeLog[AC_STICK_GAUGE_LOG_MAX - 1 - i];
                        if (value <= mark) {
                            frame = value;
                            break;
                        }
                    }
                }
                m_Gauge->setAnimeFrame(frame, 0);
                if (ac->m_StickHeld) {
                    m_Star->changeAnime("AC_Parts_Redstar_On", 0, 0, 0.0f);
                } else {
                    m_Star->changeAnime("AC_Parts_Redstar_Off", 0, 0, 0.0f);
                }
            }
            switch (ac->m_Timer) {
            case AC_STEP_READY:
            case AC_STEP_START:
                if (ac->m_Params[0] == 2) {
                    m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                }
                break;
            case AC_STEP_WAIT:
            case AC_STEP_HOLD: {
                bool stick = ac->m_Params[0] == 2;
                if (ac->m_StickReleased == 0) {
                    if (!ac->m_StickHeld) {
                        if (stick) {
                            if (m_PressDelay > 0.0f) {
                                m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                            } else {
                                m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                            }
                            if (ac->m_Timer == AC_STEP_HOLD) {
                                m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                            }
                        }
                    } else if (stick) {
                        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                        if (ac->m_Timer == AC_STEP_HOLD) {
                            m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                        }
                    }
                } else if (ac->m_StickHeld) {
                    if (stick) {
                        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                    }
                } else if (stick) {
                    m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                }
                break;
            }
            case AC_STEP_JUDGED:
            case GAUGE_TIMING_STEP_STOP:
            case GAUGE_TIMING_STEP_CLOSE_WAIT:
                if (ac->m_Params[0] == 2) {
                    if (ac->m_StickHeld) {
                        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                    } else {
                        m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                    }
                }
                break;
            }
            if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
                m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                m_Check->m_FollowOffset = math::Vec3(0.0f, 100.0f, 0.0f);
                m_Check->show();
            } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                m_Check->isShow();
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIGaugeTiming::show() {}

/** Opens the display when the command starts (ac::GaugeTimingMain). */
void UIGaugeTiming::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
        m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
        m_Stick->show();
        if (ac->m_Params[2] == 1) {
            // The long push: the second gauge carries the stick and the check.
            m_Gauge2->changeAnime("AC_Gauge_Longpush_Meter_Up", 0, 0, 0.0f);
            m_Gauge2->setAnimeFrame(0.0f, 0);
            m_Gauge2->setAnimeSpeed(0.0f, 0);
            m_Gauge2->changeAnime("AC_Gauge_Longpush_Stick", 1, 0, 0.0f);
            m_Gauge2->show();
            m_Star->hide();
            m_Base->setFollow("Lct_Gauge", m_Gauge2, false);
            m_Gauge2->setFollow("Lct_Input", m_Stick, false);
            m_Gauge->clearFollow(m_Stick);
            m_Star->clearFollow(m_Check);
            m_Gauge2->setFollow("Redstar", m_Check, false);
            m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        } else {
            m_Gauge->changeAnime("AC_NOKT1_Meter", 0, 0, 0.0f);
            m_Gauge->setAnimeFrame(0.0f, 0);
            m_Gauge->setAnimeSpeed(0.0f, 0);
            m_Gauge->show();
            m_Star->changeAnime("AC_Parts_Redstar_Off", 0, 0, 0.0f);
            m_Star->show();
            m_Base->setFollow("Lct_Gauge", m_Gauge, false);
            m_Gauge->setFollow("Lct_Redstar", m_Star, false);
            m_Gauge->setFollow("Lct_Stick", m_Stick, false);
            m_Gauge2->clearFollow(m_Stick);
            m_Gauge2->clearFollow(m_Check);
            m_Star->setFollow("Export", m_Check, false);
            m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        }
        m_Check->hide();
        m_Stick->show();
        m_Frame = 0.0f;
    }
    m_State = GAUGE_TIMING_STATE_SHOWN;
}

/** Hides the display. */
void UIGaugeTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Gauge2->hide();
    m_Star->hide();
    m_Stick->hide();
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIGaugeTiming::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Gauge2->isReady() && m_Star->isReady() &&
        m_Stick->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->hide();
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->createLocator("Lct_Stick");
        m_Gauge->hide();
        m_Gauge2->createLocator("Lct_Input");
        m_Gauge2->createLocator("Redstar");
        m_Gauge2->hide();
        m_Star->createLocator("Export");
        m_Star->hide();
        m_Stick->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIGaugeTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
