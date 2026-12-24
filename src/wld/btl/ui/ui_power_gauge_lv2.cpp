// The gauge display of an action command that mashes a button to a star.

#include "wld/btl/ui/ui_power_gauge_lv2.h"

#include <cstring>

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

// The step of the command (src/wld/btl/ac/power_gauge_lv2.cpp) once its result is out; the next two close the display.
static const s32 POWER_LV2_STEP_JUDGED = 1002;

UIPowerGaugeLv2::~UIPowerGaugeLv2() {}

/** Loads the gauge, the button, the star and the check mark. */
void UIPowerGaugeLv2::entry() {
    if (isEntried()) {
        return;
    }
    m_State = POWER_GAUGE_LV2_STATE_NONE;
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
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    UIBase::entry();
}

/** Frees the display. */
void UIPowerGaugeLv2::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UIPowerGaugeLv2::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == POWER_GAUGE_LV2_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = POWER_GAUGE_LV2_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** Draws the gauge with its levels and the button. The gauge's sound rises with it. */
void UIPowerGaugeLv2::draw() {
    if (m_State == POWER_GAUGE_LV2_STATE_SHOWN || m_State == POWER_GAUGE_LV2_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            s32 timer = ac->m_Step;
            if (static_cast<u32>(timer - POWER_LV2_STEP_JUDGED) < 3 || static_cast<u32>(timer - AC_STEP_READY) < 2) {
                m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            } else if (timer == AC_STEP_WAIT) {
                if (ac->m_PowerLv2Active && ac->m_PowerLv2Held) {
                    m_Key->changeAnime("AC_Parts_Key_Glow", 9, 0, 0.0f);
                    m_Key->setAnimeFrame(0.0f, 9);
                    m_Key->setAnimeSpeed(0.0f, 9);
                    if (!m_PushSound.isValid() && ac->m_Result == ac::ACSTATUS_WAIT) {
                        m_PushSound = snd::se::Play("push", "SE_BTL_SYS_CLDA_Button_Push_Light_lp", snd::Fade(0.0f),
                                                    0.0f, 1.0f);
                    }
                    if (ac->m_Result != ac::ACSTATUS_WAIT && m_PushSound.isValid()) {
                        snd::se::Stop(m_PushSound, snd::Fade(0.0f));
                    }
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 9, 0, 0.0f);
                    m_Key->setAnimeFrame(0.0f, 9);
                    m_Key->setAnimeSpeed(0.0f, 9);
                    if (m_PushSound.isValid()) {
                        snd::se::Stop(m_PushSound, snd::Fade(0.0f));
                    }
                }
                if (ac->m_PowerLv2Held) {
                    m_Key->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    m_Star->changeAnime("AC_Parts_Redstar_On", 1, 0, 0.0f);
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Star->changeAnime("AC_Parts_Redstar_Off", 1, 0, 0.0f);
                }
            }
            if (ac->m_Result != ac::ACSTATUS_WAIT && m_PushSound.isValid()) {
                snd::se::Stop(m_PushSound, snd::Fade(0.0f));
            }
            // The gauge's sound rises with it while the command runs.
            f32 gauge = ac->m_PowerLv2Gauge / 100.0f;
            s32 result = ac->m_Result;
            if (!(gauge <= 0.0f) && result == ac::ACSTATUS_WAIT) {
                if (!m_GaugeSound.isValid()) {
                    m_GaugeSound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (m_GaugeSound.isValid()) {
                    snd::se::SetPitch(m_GaugeSound, gauge, snd::Fade(0.0f));
                }
            } else {
                if (m_GaugeSound.isValid()) {
                    snd::se::Stop(m_GaugeSound, snd::Fade(0.0f));
                }
                m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 9, 0, 0.0f);
            }
            if (ac->m_PowerLv2HasMax) {
                if (gauge >= 1.0f) {
                    if (std::strcmp(m_Gauge->getAnimeName(8), "AC_Gauge_Meter_Max") != 0) {
                        snd::se::Play("max", "SE_BTL_SYS_Gauge_Max", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    m_Gauge->changeAnime("AC_Gauge_Meter_Max", 8, 0, 0.0f);
                    m_Gauge->setAnimeSpeed(1.0f, 8);
                } else {
                    m_Gauge->changeAnime("AC_Gauge_Meter_Up3", 8, 0, 0.0f);
                    m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 9, 0, 0.0f);
                }
            }
            // How many levels the gauge has (the edges in m_GaugeParams, in percent).
            s32 edge0 = ac->m_GaugeParams[0];
            s32 edge1 = ac->m_GaugeParams[1];
            s32 levels;
            s32 edge2;
            if (edge1 > edge0) {
                edge2 = ac->m_GaugeParams[2];
                if (edge2 <= edge1) {
                    levels = 2;
                } else {
                    levels = ac->m_GaugeParams[3] > edge2 ? 4 : 3;
                }
            } else {
                levels = 1;
                edge2 = 100;
            }
            if (ac->m_PowerLv2Active && ac->m_PowerLv2Held) {
                if (std::strcmp(m_Gauge->getAnimeName(8), "AC_Gauge_Meter_Max") == 0) {
                    m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 9, 0, 0.0f);
                } else {
                    m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 9, 0, 0.0f);
                }
            } else {
                m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 9, 0, 0.0f);
            }
            switch (levels) {
            case 1:
                m_Gauge->setAnimeFrame(0.0f, 0);
                m_Gauge->setAnimeFrame(0.0f, 10);
                m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                break;
            case 2: {
                f32 level0 = edge0 / 100.0f;
                m_Gauge->setAnimeFrame(1.0f, 0);
                m_Gauge->setAnimeFrame(0.0f, 5);
                m_Gauge->setAnimeFrame(0.0f, 6);
                m_Gauge->setAnimeFrame(level0 * 100.0f, 2);
                if (gauge < level0) {
                    m_Gauge->setAnimeFrame(0.0f, 10);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                } else {
                    m_Gauge->setAnimeFrame(1.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                }
                break;
            }
            case 3: {
                f32 level0 = edge0 / 100.0f;
                f32 level1 = edge1 / 100.0f;
                m_Gauge->setAnimeFrame(2.0f, 0);
                m_Gauge->setAnimeFrame(0.0f, 5);
                m_Gauge->setAnimeFrame(0.0f, 6);
                m_Gauge->setAnimeFrame(0.0f, 7);
                m_Gauge->setAnimeFrame(level0 * 100.0f, 2);
                m_Gauge->setAnimeFrame(level1 * 100.0f, 3);
                if (gauge < level0) {
                    m_Gauge->setAnimeFrame(0.0f, 10);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                } else if (!(gauge < level1)) {
                    m_Gauge->setAnimeFrame(2.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(level1 * 100.0f, 6);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 7);
                } else {
                    m_Gauge->setAnimeFrame(1.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                    if (m_PrevGauge < level0) {
                        snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            }
            case 4: {
                f32 level0 = edge0 / 100.0f;
                f32 level1 = edge1 / 100.0f;
                f32 level2 = edge2 / 100.0f;
                m_Gauge->setAnimeFrame(3.0f, 0);
                m_Gauge->setAnimeFrame(0.0f, 5);
                m_Gauge->setAnimeFrame(0.0f, 6);
                m_Gauge->setAnimeFrame(0.0f, 7);
                if (!ac->m_PowerLv2HasMax || !(gauge >= 1.0f)) {
                    m_Gauge->setAnimeFrame(0.0f, 8);
                }
                m_Gauge->setAnimeFrame(level0 * 100.0f, 2);
                m_Gauge->setAnimeFrame(level1 * 100.0f, 3);
                m_Gauge->setAnimeFrame(level2 * 100.0f, 4);
                if (gauge < level0) {
                    m_Gauge->setAnimeFrame(0.0f, 10);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                } else if (gauge < level1) {
                    m_Gauge->setAnimeFrame(1.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                    if (m_PrevGauge < level0) {
                        snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else if (gauge < level2) {
                    m_Gauge->setAnimeFrame(2.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(level1 * 100.0f, 6);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 7);
                    if (m_PrevGauge < level1) {
                        snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else {
                    m_Gauge->setAnimeFrame(3.0f, 10);
                    m_Gauge->setAnimeFrame(level0 * 100.0f + 1.0f, 5);
                    m_Gauge->setAnimeFrame(level1 * 100.0f, 6);
                    m_Gauge->setAnimeFrame(level2 * 100.0f, 7);
                    if (!ac->m_PowerLv2HasMax || !(gauge >= 1.0f)) {
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 8);
                    }
                }
                break;
            }
            }
            m_Gauge->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            m_Gauge->show();
            m_PrevGauge = gauge;
            if (ac->m_Result == ac::ACSTATUS_FAILED || ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIPowerGaugeLv2::show() {}

/** Hides the display and stops its sound. */
void UIPowerGaugeLv2::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    m_Check->hide();
    m_Star->hide();
    if (m_PushSound.isValid()) {
        snd::se::Stop(m_PushSound, snd::Fade(0.0f));
    }
    if (m_GaugeSound.isValid()) {
        snd::se::Stop(m_GaugeSound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIPowerGaugeLv2::start() {
    if (!(g_BattleWork->m_AC->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Gauge->changeAnime("AC_Gauge_Meter_Type", 0, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 0);
        m_Gauge->setAnimeSpeed(0.0f, 0);
        m_Gauge->changeAnime("AC_Gauge_Meter_CLDA3", 1, 0, 0.0f);
        m_Gauge->changeAnime("AC_Gauge_Meter_Type_Glow", 10, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 10);
        m_Gauge->setAnimeSpeed(0.0f, 10);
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
        m_Key->show();
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        m_Star->changeAnime("AC_Parts_Redstar_Off", 1, 0, 0.0f);
        m_Star->show();
        m_Base->setFollow("Lct_Gauge", m_Gauge, false);
        m_Gauge->setFollow("Lct_Key", m_Key, false);
        m_Gauge->setFollow("Point_Meter1", m_Check, false);
        m_Gauge->setFollow("Lct_Redstar", m_Star, false);
    }
    m_GaugeTime = 0.0f;
    m_PrevGauge = 0.0f;
    m_State = POWER_GAUGE_LV2_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIPowerGaugeLv2::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Check->isReady() &&
        m_Star->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Check->hide();
        m_Star->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIPowerGaugeLv2::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
