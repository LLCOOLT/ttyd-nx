// The gauge display of an action command that mashes a button.

#include "wld/btl/ui/ui_air_gauge.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIAirGauge::~UIAirGauge() {}

/** Loads the gauge, the button and the check mark. */
void UIAirGauge::entry() {
    if (isEntried()) {
        return;
    }
    m_State = AIR_GAUGE_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIAirGauge::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/**
 * Readies the display, keeps the button lit for 10 frames after a press, and hides it all when its closing
 * animation is over.
 */
void UIAirGauge::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == AIR_GAUGE_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Timer == AC_STEP_WAIT && ac->m_AirHoldOk) {
            if (ac->m_OutputParams[1] == 1 || m_PressTimer > 0.0f) {
                m_PressTimer =
                    ac->m_OutputParams[1] == 1 ? 10.0f : m_PressTimer - pouch::g_PouchData->fieldTimeStep;
            }
        }
    } else if (m_State == AIR_GAUGE_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = AIR_GAUGE_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** The part of draw that follows the action command. */
void UIAirGauge::drawAC() {
    if (m_State == AIR_GAUGE_STATE_SHOWN || m_State == AIR_GAUGE_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            m_Key->setAnimeFrame(0.0f, 0);
            if (ac->m_AirHoldOk) {
                if (ac->m_OutputParams[1] == 1) {
                    m_Key->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow", 9, 0, 0.0f);
                } else if (m_PressTimer > 0.0f) {
                    // Up between presses.
                    m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 9, 0, 0.0f);
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 9, 0, 0.0f);
                }
            } else {
                m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                m_Key->changeAnime("AC_Parts_Key_Glow_Off", 9, 0, 0.0f);
            }
            m_Key->show();

            f32 rate = ac->m_AirGauge / 100.0f;
            m_Gauge->setAnimeFrame(0.0f, 0);
            m_Gauge->setAnimeFrame(rate * 100.0f, 5);
            // The gauge's sound rises with it.
            if (rate <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT) {
                if (m_Sound.isValid()) {
                    snd::se::Stop(m_Sound, snd::Fade(0.0f));
                }
            } else {
                if (!m_Sound.isValid()) {
                    m_Sound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (m_Sound.isValid()) {
                    snd::se::SetPitch(m_Sound, rate, snd::Fade(0.0f));
                }
            }
            m_Gauge->setLocatorScale("Step1", 1.0f, 1.0f, 1.0f);
            m_Step = 0;
            m_Gauge->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            m_Gauge->show();

            if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
                m_Check->m_FollowOffset = math::Vec3(0.0f, 150.0f, 0.0f);
                m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                m_Check->show();
            } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                m_Check->isShow();
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIAirGauge::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIAirGauge::show() {}

/** Hides the display and stops its sound. */
void UIAirGauge::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIAirGauge::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            m_Base->show();
        }
        m_Gauge->changeAnime("AC_Gauge_Meter_Type", 0, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 0);
        m_Gauge->setAnimeSpeed(0.0f, 0);
        m_Gauge->changeAnime("AC_Gauge_Meter_Key", 1, 0, 0.0f);
        m_Gauge->changeAnime("AC_Gauge_Meter_Point1", 2, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 2);
        m_Gauge->setAnimeSpeed(0.0f, 2);
        m_Gauge->changeAnime("AC_Gauge_Meter_Point2", 3, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 3);
        m_Gauge->setAnimeSpeed(0.0f, 3);
        m_Gauge->changeAnime("AC_Gauge_Meter_Point3", 4, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 4);
        m_Gauge->setAnimeSpeed(0.0f, 4);
        m_Gauge->changeAnime("AC_Gauge_Meter_Up0", 5, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 5);
        m_Gauge->setAnimeSpeed(0.0f, 5);
        m_Gauge->changeAnime("AC_Gauge_Meter_Up1", 6, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 6);
        m_Gauge->setAnimeSpeed(0.0f, 6);
        m_Gauge->changeAnime("AC_Gauge_Meter_Up2", 7, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 7);
        m_Gauge->setAnimeSpeed(0.0f, 7);
        m_Gauge->changeAnime("AC_Gauge_Meter_Up3", 8, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 8);
        m_Gauge->setAnimeSpeed(0.0f, 8);
        m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Key->setAnimeFrame(0.0f, 0);
        m_Key->setAnimeSpeed(0.0f, 0);
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        m_Base->setFollow("Lct_Gauge", m_Gauge, false);
        m_Gauge->setFollow("Lct_Key", m_Key, false);
        m_Gauge->setFollow("Point_Meter1", m_Check, false);
    }
    m_Step = 0;
    m_PrevGauge = 0.0f;
    m_PressTimer = 0.0f;
    m_State = AIR_GAUGE_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIAirGauge::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Mash");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIAirGauge::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
