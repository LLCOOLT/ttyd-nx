// The gauge display of the action commands that mash a button or the stick by levels (unit wld/btl/ui/ui_repeat_dly_lv, 0x710080d8d8).

#include "wld/btl/ui/ui_repeat_dly_lv.h"

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIRepeatDlyLv::~UIRepeatDlyLv() {}

void UIRepeatDlyLv::entry() {
    if (isEntried()) {
        return;
    }
    m_State = REPEAT_DLY_LV_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Key2 = new UILayer(m_Manager);
    addChild(m_Key2);
    m_Key2->load("key2", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    UIBase::entry();
}

void UIRepeatDlyLv::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

// The frames a key glows after it is pressed.
static const f32 REPEAT_DLY_LV_KEY_GLOW = 12.0f;

// 0x710080e3bc
void UIRepeatDlyLv::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == REPEAT_DLY_LV_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = REPEAT_DLY_LV_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
        return;
    }
    if (m_State != REPEAT_DLY_LV_STATE_SHOWN) {
        return;
    }
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_Timer != 1000) {
        return;
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    m_KeyGlow = m_KeyGlow - step > 0.0f ? m_KeyGlow - step : 0.0f;
    m_Key2Glow = m_Key2Glow - step > 0.0f ? m_Key2Glow - step : 0.0f;
    // Which keys light the glow, by the kind of command (m_Params[0]).
    u32 pressed;
    switch (ac->m_Params[0]) {
    case 1:
        if (ac->m_Flag & 0x20) {
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_A) {
                m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
            } else {
                m_KeyGlow = 0.0f;
            }
            return;
        }
        pressed = g_BtlPads[0].m_Trigger[0] & BTLPAD_A;
        break;
    case 7:
        if (g_BtlPads[0].m_Trigger[0] & BTLPAD_STICK_LEFT) {
            m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
        }
        return;
    case 11:
        if (!(g_BtlPads[0].m_Trigger[0] & ac->m_RepeatLvKey)) {
            return;
        }
        if (ac->m_RepeatLvKey == BTLPAD_B) {
            m_Key2Glow = REPEAT_DLY_LV_KEY_GLOW;
        } else if (ac->m_RepeatLvKey == BTLPAD_A) {
            m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
        }
        return;
    case 14:
        pressed = g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_LEFT | BTLPAD_STICK_RIGHT);
        break;
    case 15:
        if (!(g_BtlPads[0].m_Trigger[0] & ac->m_RepeatLvKey)) {
            return;
        }
        if (ac->m_RepeatLvKey == BTLPAD_TRIGGERRIGHT) {
            m_Key2Glow = REPEAT_DLY_LV_KEY_GLOW;
        } else if (ac->m_RepeatLvKey == BTLPAD_TRIGGERLEFT) {
            m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
        }
        return;
    default:
        pressed = g_BtlPads[0].m_Trigger[0] & BTLPAD_TRIGGERRIGHT;
        break;
    }
    if (pressed != 0) {
        m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
    }
}

// 0x710080e5a8
void UIRepeatDlyLv::draw() {
    if (m_State == REPEAT_DLY_LV_STATE_SHOWN || m_State == REPEAT_DLY_LV_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            // The key faces glow while a press is fresh, until the command closes (steps past
            // 1001).
            switch (ac->m_Params[0]) {
            case 11:
            case 15:
                if (ac->m_Timer <= 1001) {
                    m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key->setAnimeFrame(0.0f, 0);
                    m_Key->changeAnime(m_KeyGlow > 0.0f ? "AC_Parts_Key_Glow" : "AC_Parts_Key_Glow_Off", 10, 0,
                                       0.0f);
                    m_Key->show();
                    m_Key2->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key2->setAnimeFrame(0.0f, 0);
                    m_Key2->changeAnime(m_Key2Glow > 0.0f ? "AC_Parts_Key_Glow" : "AC_Parts_Key_Glow_Off", 10,
                                        0, 0.0f);
                    m_Key2->show();
                    m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                    m_Mash->setAnimeFrame(0.0f, 0);
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    m_Key2->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                }
                break;
            default:
                // TODO: the faces of the other kinds (the key named by m_RepeatLvKey, the stick).
                break;
            }
            // TODO: about 6 KB not drafted: the push sounds when m_RepeatLvCount changes
            // (m_PrevCount), the gauge and its loop sound SE_BTL_SYS_Power_Gauge_lp, the charge
            // voices V_BTL_TYUR_Slap_Charge_lp and V_BTL_YOSB_Charge_lp (m_ChargeVoiceTime*),
            // the level sounds SE_BTL_SYS_Gauge_Lv1, Lv2 and SE_BTL_SYS_Gauge_Max as
            // m_GaugeValue passes the levels since m_PrevGaugeValue, and the AC_TYUR3_Percent
            // text (m_PercentWidth).
            m_PrevCount = ac->m_RepeatLvCount;
        }
    }
    UIBase::draw();
}

void UIRepeatDlyLv::show() {}

void UIRepeatDlyLv::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    m_Mash->hide();
    m_Stick->hide();
    m_Check->hide();
    m_Star->hide();
    if (m_Sounds[0].isValid()) {
        snd::se::Stop(m_Sounds[0], snd::Fade(0.0f));
    }
    if (m_Sounds[1].isValid()) {
        snd::se::Stop(m_Sounds[1], snd::Fade(0.0f));
    }
    if (m_Sounds[2].isValid()) {
        snd::se::Stop(m_Sounds[2], snd::Fade(0.0f));
    }
    if (m_Sounds[3].isValid()) {
        snd::se::Stop(m_Sounds[3], snd::Fade(0.0f));
    }
}

// 0x71008103b0
void UIRepeatDlyLv::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Gauge->changeAnime("AC_Gauge_Meter_Type", 0, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 0);
        m_Gauge->setAnimeSpeed(0.0f, 0);
        m_Gauge->changeAnime("AC_Gauge_Meter_Type_Glow", 11, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 11);
        m_Gauge->setAnimeSpeed(0.0f, 11);
        if (m_Gauge->m_ModelCreated) {
            m_Gauge->m_Model->getObj()->m_VisibilityAnimToScale = true;
        }
        const char* meter;
        switch (ac->m_Params[0]) {
        case 1:
            meter = (ac->m_Flag & 0x20) ? "AC_Gauge_Meter_TYUR3" : "AC_Gauge_Meter_Key";
            break;
        case 7:
        case 14:
            meter = "AC_Gauge_Meter_Stick";
            break;
        case 11:
            meter = "AC_Gauge_Meter_Key_AB";
            break;
        case 15:
            meter = "AC_Gauge_Meter_Key_LR";
            break;
        default:
            meter = "AC_Gauge_Meter_Key2";
            break;
        }
        m_Gauge->changeAnime(meter, 1, 0, 0.0f);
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
        m_Gauge->changeAnime("AC_Gauge_Meter_Down", 9, 0, 0.0f);
        m_Gauge->setAnimeFrame(100.0f, 9);
        m_Gauge->setAnimeSpeed(0.0f, 9);
        m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Key->setAnimeFrame(0.0f, 0);
        m_Key->setAnimeSpeed(0.0f, 0);
        m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
        m_Key->setAnimeFrame(0.0f, 1);
        m_Mash->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
        m_Mash->setAnimeFrame(0.0f, 0);
        m_Mash->setAnimeSpeed(0.0f, 0);
        m_Key2->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Key2->setAnimeFrame(0.0f, 0);
        m_Key2->setAnimeSpeed(0.0f, 0);
        m_Key2->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
        m_Key2->setAnimeFrame(6.0f, 1);
        m_Stick->changeAnime("AC_Parts_Stick_LR_Mash", 1, 0, 0.0f);
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        m_Star->changeAnime("AC_Parts_Redstar_Type_Cross", 0, 0, 0.0f);
        m_Star->changeAnime("AC_Parts_Redstar_On", 1, 0, 0.0f);
        m_Base->setFollow("Lct_Gauge", m_Gauge, false);
        switch (ac->m_Params[0]) {
        case 1:
            m_Gauge->setFollow("Lct_Key", m_Key, false);
            m_Gauge->setFollow("Lct_Mash", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            if (ac->m_Flag & 0x20) {
                m_Gauge->setFollow("Lct_Redstar", m_Star, false);
            }
            break;
        case 7:
        case 14:
            m_Gauge->setFollow("Lct_Stick", m_Stick, false);
            m_Gauge->setFollow("Lct_Mash", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            break;
        case 11:
            m_Gauge->setFollow("Lct_Key_B", m_Key, false);
            m_Gauge->setFollow("Lct_Key_A", m_Key2, false);
            m_Gauge->setFollow("Lct_Mash_AB", m_Mash, false);
            break;
        case 15:
            m_Gauge->setFollow("Lct_Key_L", m_Key, false);
            m_Gauge->setFollow("Lct_Key_R", m_Key2, false);
            m_Gauge->setFollow("Lct_Mash_LR", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            break;
        default:
            m_Gauge->setFollow("Lct_Key", m_Key, false);
            m_Gauge->setFollow("Lct_Mash", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            break;
        }
    }
    m_PrevCount = 0;
    m_GaugeValue = 0.0f;
    m_PrevGaugeValue = 0.0f;
    m_KeyGlow = 0.0f;
    m_Key2Glow = 0.0f;
    m_State = REPEAT_DLY_LV_STATE_SHOWN;
}

void UIRepeatDlyLv::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Key2->isReady() && m_Mash->isReady() && m_Stick->isReady() && m_Check->isReady() && m_Star->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Key_L");
        m_Gauge->createLocator("Lct_Key_R");
        m_Gauge->createLocator("Lct_Key_A");
        m_Gauge->createLocator("Lct_Key_B");
        m_Gauge->createLocator("Lct_Mash");
        m_Gauge->createLocator("Lct_Stick");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Key2->createLocator("Lct_Check");
        m_Stick->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Key2->hide();
        m_Stick->hide();
        m_Mash->hide();
        m_Check->hide();
        m_Star->hide();
        m_Ready = true;
    }
}

const UIType* UIRepeatDlyLv::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
