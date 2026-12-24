// The display of an action command that mashes a button to escape.

#include "wld/btl/ui/ui_repeat_dly.h"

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

UIRepeatDly::~UIRepeatDly() {}

/** Loads the meter and the buttons to mash. */
void UIRepeatDly::entry() {
    if (isEntried()) {
        return;
    }
    m_State = REPEAT_DLY_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Escape = new UILayer(m_Manager);
    addChild(m_Escape);
    m_Escape->load("escape", "ui/battle", "AC_Escape");
    m_Escape2 = new UILayer(m_Manager);
    addChild(m_Escape2);
    m_Escape2->load("escape", "ui/battle", "AC_KURS4");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Key2 = new UILayer(m_Manager);
    addChild(m_Key2);
    m_Key2->load("key", "ui/battle", "AC_Parts_Key");
    m_Mash2 = new UILayer(m_Manager);
    addChild(m_Mash2);
    m_Mash2->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIRepeatDly::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/**
 * Keeps the button lit for a moment after each press, with a sound, and hides the display when its closing
 * animation is over.
 */
void UIRepeatDly::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == REPEAT_DLY_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if ((ac->m_Unit == nullptr || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) &&
            ac->m_Timer == AC_STEP_WAIT) {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            m_PressTimer = std::max(m_PressTimer - step, 0.0f);
            u32 key = ac->m_MashKey;
            u32 first = ac->m_MashKeys[0];
            u32 second = ac->m_MashKeys[1];
            key = key == first ? first : second;
            if (g_BtlPads[0].m_Trigger[0] & key) {
                m_PressTimer = ac->m_Params[0] == REPEAT_DLY_MODE_TWO_KEYS ? 10.0f : 12.0f;
                snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
    } else if (m_State == REPEAT_DLY_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = REPEAT_DLY_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** Lights the key while it is being pressed (the two-button game's keys). */
static inline void ChangeKeyType(UILayer* key, f32 timer) {
    if (timer > 0.0f) {
        key->changeAnime("AC_Parts_Key_Glow", 0, 0, 0.0f);
    } else {
        key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    }
}

/** The part of draw that follows the action command. */
void UIRepeatDly::drawAC() {
    if (m_State == REPEAT_DLY_STATE_SHOWN || m_State == REPEAT_DLY_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Params[0] == REPEAT_DLY_MODE_TWO_KEYS) {
                // Two buttons, mashed in turn: the one to press now is lit.
                if (ac->m_Timer == AC_STEP_WAIT) {
                    if (ac->m_MashKey == ac->m_MashKeys[0]) {
                        m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                        m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                        ChangeKeyType(m_Key, m_PressTimer);
                    } else {
                        m_Key->changeAnime("AC_Parts_Key_Dark", 1, 0, 0.0f);
                        m_Mash->changeAnime("AC_Parts_Mash_Off", 1, 0, 0.0f);
                        m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
                    }
                    m_Key->setAnimeFrame(0.0f, 0);
                    m_Key->setAnimeSpeed(0.0f, 0);
                    if (ac->m_MashKey == ac->m_MashKeys[1]) {
                        m_Key2->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                        m_Mash2->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                        ChangeKeyType(m_Key2, m_PressTimer);
                    } else {
                        m_Key2->changeAnime("AC_Parts_Key_Dark", 1, 0, 0.0f);
                        m_Mash2->changeAnime("AC_Parts_Mash_Off", 1, 0, 0.0f);
                        m_Key2->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
                    }
                    m_Key2->setAnimeFrame(1.0f, 0);
                    m_Key2->setAnimeSpeed(0.0f, 0);
                } else {
                    // FAKE: the keys' address is taken first, which keeps this comparison apart from the one above.
                    u32* keys = ac->m_MashKeys;
                    if (ac->m_MashKey == keys[0]) {
                        m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                        m_Key2->changeAnime("AC_Parts_Key_Dark", 1, 0, 0.0f);
                    } else {
                        m_Key2->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                        m_Key->changeAnime("AC_Parts_Key_Dark", 1, 0, 0.0f);
                    }
                    m_Mash->changeAnime("AC_Parts_Mash_Off", 1, 0, 0.0f);
                    m_Mash2->changeAnime("AC_Parts_Mash_Off", 1, 0, 0.0f);
                }
                m_Key->show();
                m_Mash->show();
                m_Key2->show();
                m_Mash2->show();
            } else {
                // One button: the key's face shows which.
                switch (ac->m_MashKey) {
                case BTLPAD_A:
                    m_Key->setAnimeFrame(0.0f, 0);
                    break;
                case BTLPAD_B:
                    m_Key->setAnimeFrame(1.0f, 0);
                    break;
                case BTLPAD_Y:
                    m_Key->setAnimeFrame(2.0f, 0);
                    break;
                case BTLPAD_X:
                    m_Key->setAnimeFrame(3.0f, 0);
                    break;
                case BTLPAD_TRIGGERLEFT:
                    m_Key->setAnimeFrame(4.0f, 0);
                    break;
                case BTLPAD_TRIGGERRIGHT:
                    m_Key->setAnimeFrame(5.0f, 0);
                    break;
                default:
                    m_Key->setAnimeFrame(6.0f, 0);
                    break;
                }
                m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                if (m_PressTimer > 0.0f) {
                    m_Key->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                }
                m_Key->show();
                m_Mash->show();
            }
            f32 gauge = ac->m_MashGauge;
            f32 goal = ac->m_MashGoal;
            if (ac->m_Params[0] == REPEAT_DLY_MODE_TWO_KEYS) {
                // The gauge stops at the goal, with a sound when it gets there.
                if (!(gauge < goal)) {
                    if (m_Escape2->getAnimeFrame(0) < goal) {
                        snd::se::Play("ok", "SE_BTL_SYS_Gauge_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    m_Escape2->setAnimeFrame(goal, 0);
                } else {
                    m_Escape2->setAnimeFrame(gauge, 0);
                }
                m_Escape2->setAnimeFrame(gauge, 2);
                m_Escape2->setAnimeFrame(goal, 1);
                if (m_PressTimer > 0.0f) {
                    m_Escape2->changeAnime("AC_KURS4_Glow", 3, 0, 0.0f);
                } else {
                    m_Escape2->changeAnime("AC_KURS4_Glow_Off", 3, 0, 0.0f);
                }
                m_Escape2->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                m_Escape2->show();
                if (gauge <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT) {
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
            } else {
                m_Escape->setAnimeFrame(goal, 2);
                m_Escape->setAnimeFrame(gauge, 1);
                if (m_PressTimer > 0.0f) {
                    m_Escape->changeAnime("AC_Escape_Glow", 3, 0, 0.0f);
                } else {
                    m_Escape->changeAnime("AC_Escape_Glow_Off", 3, 0, 0.0f);
                }
                m_Escape->show();
                m_Escape->setText("AC_Escape_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                m_Escape->setText("AC_Escape_NG", "Txt_NG", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                if (gauge >= goal) {
                    m_Escape->changeAnime("AC_Escape_OK", 0, 0, 0.0f);
                } else {
                    m_Escape->changeAnime("AC_Escape_NG", 0, 0, 0.0f);
                }
                if (gauge <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT) {
                    if (m_Sound.isValid()) {
                        snd::se::Stop(m_Sound, snd::Fade(0.0f));
                    }
                } else {
                    if (!m_Sound.isValid() && ac->m_Timer == AC_STEP_WAIT &&
                        (ac->m_Unit == nullptr || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT))) {
                        m_Sound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    if (m_Sound.isValid()) {
                        snd::se::SetPitch(m_Sound, gauge / 100.0f, snd::Fade(0.0f));
                    }
                }
            }
            if (ac->m_Result == ac::ACSTATUS_FAILED || ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIRepeatDly::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIRepeatDly::show() {}

/** Opens the display when the command starts (ac::RepeatDlyMain). */
void UIRepeatDly::start() {
    ACWork* ac = g_BattleWork->m_AC;
    // The two-button game shows even when the unit is confused.
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) || ac->m_Params[0] == REPEAT_DLY_MODE_TWO_KEYS) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        if (ac->m_Params[0] == REPEAT_DLY_MODE_TWO_KEYS) {
            m_Escape2->changeAnime("AC_KURS4_Meter_Up_NG", 0, 0, 0.0f);
            m_Escape2->setAnimeFrame(0.0f, 0);
            m_Escape2->setAnimeSpeed(0.0f, 0);
            m_Escape2->changeAnime("AC_KURS4_Meter_Up_OK", 2, 0, 0.0f);
            m_Escape2->setAnimeFrame(0.0f, 2);
            m_Escape2->setAnimeSpeed(0.0f, 2);
            m_Escape2->changeAnime("AC_KURS4_Point_OK", 1, 0, 0.0f);
            m_Escape2->setAnimeFrame(0.0f, 1);
            m_Escape2->setAnimeSpeed(0.0f, 1);
            m_Escape2->changeAnime("AC_KURS4_Glow_oFf", 3, 0, 0.0f);
            m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Key->setAnimeFrame(0.0f, 0);
            m_Key->setAnimeSpeed(0.0f, 0);
            m_Mash->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
            m_Mash->setAnimeFrame(0.0f, 0);
            m_Mash->setAnimeSpeed(0.0f, 0);
            m_Key2->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Key2->setAnimeFrame(1.0f, 0);
            m_Key2->setAnimeSpeed(0.0f, 0);
            m_Mash2->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
            m_Mash2->setAnimeFrame(0.0f, 0);
            m_Mash2->setAnimeSpeed(0.0f, 0);
            m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
            m_Check->hide();
            m_Base->setFollow("Lct_KURS4", m_Escape2, false);
            m_Escape2->setFollow("Lct_Key1", m_Key, false);
            m_Escape2->setFollow("Lct_Mash1", m_Mash, false);
            m_Escape2->setFollow("Lct_Key2", m_Key2, false);
            m_Escape2->setFollow("Lct_Mash2", m_Mash2, false);
            m_Escape2->setFollow("OK_Point", m_Check, false);
        } else {
            m_Escape->changeAnime("AC_Escape_Bar_Move", 2, 0, 0.0f);
            m_Escape->setAnimeFrame(0.0f, 2);
            m_Escape->setAnimeSpeed(0.0f, 2);
            m_Escape->changeAnime("AC_Escape_Meter_Up", 1, 0, 0.0f);
            m_Escape->setAnimeFrame(0.0f, 1);
            m_Escape->setAnimeSpeed(0.0f, 1);
            m_Escape->changeAnime("AC_Escape_Glow_Off", 3, 0, 0.0f);
            m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Key->setAnimeFrame(0.0f, 0);
            m_Key->setAnimeSpeed(0.0f, 0);
            m_Key->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
            m_Mash->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
            m_Mash->setAnimeFrame(0.0f, 0);
            m_Mash->setAnimeSpeed(0.0f, 0);
            m_Base->setFollow("Lct_Gauge", m_Escape, false);
            m_Escape->setFollow("Lct_Key", m_Key, false);
            m_Escape->setFollow("Lct_Mash", m_Mash, false);
        }
    }
    m_PressTimer = 0.0f;
    m_State = REPEAT_DLY_STATE_SHOWN;
}

/** Hides the display and stops its sound. */
void UIRepeatDly::hide() {
    m_Base->hide();
    m_Escape->hide();
    m_Escape2->hide();
    m_Key->hide();
    m_Mash->hide();
    m_Key2->hide();
    m_Mash2->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIRepeatDly::setup() {
    if (m_Base->isReady() && m_Escape->isReady() && m_Escape2->isReady() && m_Key->isReady() &&
        m_Mash->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Escape->createLocator("Lct_Key");
        m_Escape->createLocator("Lct_Mash");
        m_Escape2->createLocator("Lct_Key1");
        m_Escape2->createLocator("Lct_Key2");
        m_Escape2->createLocator("Lct_Mash1");
        m_Escape2->createLocator("Lct_Mash2");
        m_Escape2->createLocator("OK_Point");
        m_Base->hide();
        m_Escape->hide();
        m_Escape2->hide();
        m_Key->hide();
        m_Mash->hide();
        m_Key2->hide();
        m_Mash2->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIRepeatDly::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
