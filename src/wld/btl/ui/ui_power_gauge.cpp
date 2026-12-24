// The gauge display of an action command that holds a button.

#include "wld/btl/ui/ui_power_gauge.h"

#include <algorithm>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIPowerGauge::~UIPowerGauge() {}

/** Loads the gauge, the buttons and the check mark. */
void UIPowerGauge::entry() {
    if (isEntried()) {
        return;
    }
    m_State = POWER_GAUGE_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Plate = new UILayer(m_Manager);
    addChild(m_Plate);
    m_Plate->load("plate", "ui/battle", "AC_Gauge_Longpush");
    m_Plate2 = new UILayer(m_Manager);
    addChild(m_Plate2);
    m_Plate2->load("plate", "ui/battle", "AC_TYUR2");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Button2 = new UILayer(m_Manager);
    addChild(m_Button2);
    m_Button2->load("button", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIPowerGauge::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Counts down the press delay while the action command takes input; holding the keys ends it. */
void UIPowerGauge::updatePress() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case AC_STEP_READY:
        m_PressDelay = 15.0f;
        break;
    case AC_STEP_START:
    case AC_STEP_WAIT:
    case AC_STEP_HOLD:
    case AC_STEP_JUDGED:
        if (m_PressDelay > 0.0f) {
            m_PressDelay = std::max(m_PressDelay - pouch::g_PouchData->fieldTimeStep, 0.0f);
            if (ac->m_PowerKeys & g_BtlPads[0].m_Hold[0]) {
                m_PressDelay = 0.0f;
            }
        }
        break;
    }
}

/**
 * Counts the frames before the button is shown pressed, and hides the display when its closing animation is
 * over.
 */
void UIPowerGauge::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == POWER_GAUGE_STATE_SHOWN) {
        updatePress();
    } else if (m_State == POWER_GAUGE_STATE_STOPPED) {
        updatePress();
    } else if (m_State == POWER_GAUGE_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = POWER_GAUGE_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** The part of draw that follows the action command. */
void UIPowerGauge::drawAC() {
    if (m_State == POWER_GAUGE_STATE_SHOWN || m_State == POWER_GAUGE_STATE_STOPPED ||
        m_State == POWER_GAUGE_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            f32 gauge = ac->m_PowerGauge;
            if (ac->m_Params[0] == 1) {
                // The two-stage gauge: the fill, the mark and the full end.
                s32 mark = ac->m_Params[4];
                if (mark > 98) {
                    mark = 99;
                }
                f32 mark_frame = static_cast<f32>(mark);
                m_Plate2->setAnimeFrame(gauge, 2);
                m_Plate2->setAnimeFrame(mark_frame, 0);
                m_Plate2->setAnimeFrame(100.0f, 1);
            } else {
                m_Plate->setAnimeFrame(gauge, 0);
            }
            if (ac->m_Flag & ac::ACFLAG_ACPOWERGAUGE_GAUGE_DISP_SIGNAL) {
                if (gauge >= static_cast<f32>(ac->m_Params[4]) && gauge <= 100.0f) {
                    m_Plate->setAnimeFrame(100.0f, 0);
                } else if (ac->m_Result == ac::ACSTATUS_FAILED && gauge > 100.0f) {
                    m_Plate->setAnimeFrame(99.0f, 0);
                }
            }
            // The gauge's sound rises with it.
            if (gauge <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT || m_State != POWER_GAUGE_STATE_SHOWN) {
                if (m_Sound.isValid()) {
                    snd::se::Stop(m_Sound, snd::Fade(0.0f));
                }
            } else {
                if (!m_Sound.isValid()) {
                    m_Sound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (m_Sound.isValid()) {
                    snd::se::SetPitch(m_Sound, gauge / 100.0f, snd::Fade(0.0f));
                }
            }
            // The button's face.
            switch (ac->m_Params[0]) {
            case 0:
                m_Button->setAnimeFrame(4.0f, 0);
                m_Button2->setAnimeFrame(5.0f, 0);
                break;
            case 1:
                m_Button->setAnimeFrame(0.0f, 0);
                break;
            case 2:
                m_Button->setAnimeFrame(0.0f, 0);
                break;
            case 3:
                m_Button->setAnimeFrame(5.0f, 0);
                break;
            }
            if (ac->m_Timer == AC_STEP_READY || ac->m_Timer == AC_STEP_START) {
                m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            } else if (ac->m_Timer == AC_STEP_WAIT || ac->m_Timer == AC_STEP_HOLD) {
                if (ac->m_PowerHoldMode == 0) {
                    if ((ac->m_PowerGauge >= static_cast<f32>(ac->m_Params[4]) && ac->m_PowerGauge <= 100.0f) ||
                        ac->m_OutputParams[0] == 0) {
                        if (ac->m_Params[0] != 0) {
                            m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                            if (ac->m_Timer == AC_STEP_WAIT) {
                                if (m_PressDelay > 0.0f) {
                                    m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                                } else {
                                    m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                                }
                                m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                            } else if (ac->m_Timer == AC_STEP_HOLD) {
                                m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                                m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                            }
                        }
                    } else if (ac->m_Params[0] != 0) {
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        if (ac->m_Timer == AC_STEP_HOLD) {
                            m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                        }
                    }
                } else if (ac->m_PowerGauge >= static_cast<f32>(ac->m_Params[4]) &&
                           ac->m_PowerGauge <= 100.0f) {
                    if (ac->m_Params[0] != 0) {
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    }
                } else if (ac->m_Params[0] != 0) {
                    m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                }
            }
            if (ac->m_Result != ac::ACSTATUS_WAIT) {
                if (ac->m_PowerHoldMode != 0 && ac->m_PowerStep == 2) {
                    m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                }
                if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                    m_Check->isShow();
                    // The check sits lower over the two-stage gauge.
                    bool two_stage = ac->m_Params[0] == 1;
                    math::Vec3& offset = m_Check->m_FollowOffset;
                    offset = math::Vec3(0.0f, two_stage ? 0.0f : 100.0f, 0.0f);
                    m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                    m_Check->isShow();
                    m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                }
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIPowerGauge::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIPowerGauge::show() {}

/** Hides the display and stops its sound. */
void UIPowerGauge::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plate->hide();
    m_Plate2->hide();
    m_Button->hide();
    m_Button2->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIPowerGauge::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Button->setAnimeFrame(0.0f, 0);
        m_Button->setAnimeSpeed(0.0f, 0);
        m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
        m_Button->show();
        m_Button2->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Button2->setAnimeFrame(0.0f, 0);
        m_Button2->setAnimeSpeed(0.0f, 0);
        m_Button2->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
        // The kind of gauge (m_Params[0]): 1 is Goombella's bar, 2 a held key, else L and R.
        UILayer* plate;
        switch (ac->m_Params[0]) {
        case 1:
            m_Plate2->changeAnime("AC_TYUR2_Meter_Left", 0, 0, 0.0f);
            m_Plate2->setAnimeFrame(0.0f, 0);
            m_Plate2->setAnimeSpeed(0.0f, 0);
            m_Plate2->changeAnime("AC_TYUR2_Meter_Right", 1, 0, 0.0f);
            m_Plate2->setAnimeFrame(0.0f, 1);
            m_Plate2->setAnimeSpeed(0.0f, 1);
            m_Plate2->changeAnime("AC_TYUR2_Bar_Move", 2, 0, 0.0f);
            m_Plate2->setAnimeFrame(0.0f, 2);
            m_Plate2->setAnimeSpeed(0.0f, 2);
            m_Plate2->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            plate = m_Plate2;
            break;
        case 2:
            m_Plate->changeAnime("AC_Gauge_Longpush_Meter_Up", 0, 0, 0.0f);
            m_Plate->setAnimeFrame(0.0f, 0);
            m_Plate->setAnimeSpeed(0.0f, 0);
            m_Plate->changeAnime("AC_Gauge_Longpush_Key", 1, 0, 0.0f);
            plate = m_Plate;
            break;
        default:
            m_Plate->changeAnime("AC_Gauge_Longpush_Meter_Up", 0, 0, 0.0f);
            m_Plate->setAnimeFrame(0.0f, 0);
            m_Plate->setAnimeSpeed(0.0f, 0);
            m_Plate->changeAnime("AC_Gauge_Longpush_LR", 1, 0, 0.0f);
            plate = m_Plate;
            break;
        }
        plate->show();
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        // The held key and the L/R arms are the same.
        UILayer** follower;
        UILayer** owner;
        const char* checkLocator;
        switch (ac->m_Params[0]) {
        case 1:
            m_Base->setFollow("Lct_TYUR2", m_Plate2, false);
            m_Plate2->setFollow("Lct_Key", m_Button, false);
            follower = &m_Plate;
            owner = &m_Button;
            checkLocator = "Lct_Check";
            break;
        case 2:
            m_Base->setFollow("Lct_Gauge", m_Plate, false);
            m_Plate->setFollow("Lct_Input", m_Button, false);
            follower = &m_Button;
            owner = &m_Plate;
            checkLocator = "Redstar";
            break;
        default:
            m_Base->setFollow("Lct_Gauge", m_Plate, false);
            m_Plate->setFollow("Lct_Input", m_Button, false);
            follower = &m_Button;
            owner = &m_Plate;
            checkLocator = "Redstar";
            break;
        }
        (*follower)->clearFollow(m_Check);
        (*owner)->setFollow(checkLocator, m_Check, false);
    }
    m_PressDelay = 0.0f;
    m_State = POWER_GAUGE_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIPowerGauge::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Plate2->isReady() && m_Button->isReady() &&
        m_Button2->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->createLocator("Lct_TYUR2");
        m_Base->hide();
        m_Plate->createLocator("Lct_Input");
        m_Plate->createLocator("Redstar");
        m_Plate->hide();
        m_Plate2->createLocator("Lct_Key");
        m_Plate2->hide();
        m_Button->hide();
        m_Button2->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIPowerGauge::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
