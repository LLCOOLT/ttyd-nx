// The gauge display of the action commands that mash a button or the stick by levels.

#include "wld/btl/ui/ui_repeat_dly_lv.h"

#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIRepeatDlyLv::~UIRepeatDlyLv() {}

/** Loads the gauge, the buttons, the stick, the star and the check mark. */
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

/** Frees the display. */
void UIRepeatDlyLv::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** The frames a key glows after it is pressed. */
static const f32 REPEAT_DLY_LV_KEY_GLOW = 12.0f;

/**
 * Keeps the button or stick lit for a moment after each press, and hides the display when its closing
 * animation is over.
 */
void UIRepeatDlyLv::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == REPEAT_DLY_LV_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Timer != AC_STEP_WAIT) {
            return;
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        m_KeyGlow -= step;
        if (m_KeyGlow < 0.0f) {
            m_KeyGlow = 0.0f;
        }
        m_Key2Glow -= step;
        if (m_Key2Glow < 0.0f) {
            m_Key2Glow = 0.0f;
        }
        // Which keys light the glow, by the kind of command (m_Params[0]).
        switch (ac->m_Params[0]) {
        case REPEAT_DLY_LV_KEY_A:
            if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                if (g_BtlPads[0].m_Hold[0] & BTLPAD_A) {
                    m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
                } else {
                    m_KeyGlow = 0.0f;
                }
            } else if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
                m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
            }
            break;
        case REPEAT_DLY_LV_KEY_STICK_FLICK:
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_STICK_LEFT) {
                m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
            }
            break;
        case REPEAT_DLY_LV_KEY_A_B:
            if (ac->m_RepeatLvKey & g_BtlPads[0].m_Trigger[0]) {
                if (ac->m_RepeatLvKey == BTLPAD_A) {
                    m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
                } else if (ac->m_RepeatLvKey == BTLPAD_B) {
                    m_Key2Glow = REPEAT_DLY_LV_KEY_GLOW;
                }
            }
            break;
        case REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT:
            if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_STICK_LEFT | BTLPAD_STICK_RIGHT)) {
                m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
            }
            break;
        case REPEAT_DLY_LV_KEY_L_R:
            if (ac->m_RepeatLvKey & g_BtlPads[0].m_Trigger[0]) {
                if (ac->m_RepeatLvKey == BTLPAD_TRIGGERLEFT) {
                    m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
                } else if (ac->m_RepeatLvKey == BTLPAD_TRIGGERRIGHT) {
                    m_Key2Glow = REPEAT_DLY_LV_KEY_GLOW;
                }
            }
            break;
        default:
            if (g_BtlPads[0].m_Trigger[0] & BTLPAD_TRIGGERRIGHT) {
                m_KeyGlow = REPEAT_DLY_LV_KEY_GLOW;
            }
            break;
        }
    } else if (m_State == REPEAT_DLY_LV_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = REPEAT_DLY_LV_STATE_NONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** The battle's partner (BattleWork::getParty). */
// FAKE: a copy of it with always_inline: the original has it inlined at each use.
__attribute__((always_inline)) static inline unit::BTLUNIT* PartyUnit(BattleWork* work) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = work->m_Units[i];
        if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
            return unit;
        }
    }
    return nullptr;
}

/** Draws the gauge with its levels, what to mash, and the result. */
void UIRepeatDlyLv::draw() {
    if (m_State == REPEAT_DLY_LV_STATE_SHOWN || m_State == REPEAT_DLY_LV_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            switch (ac->m_Params[0]) {
            case REPEAT_DLY_LV_KEY_X_Y:
                break;
            default:
                if (ac->m_Params[0] != REPEAT_DLY_LV_KEY_STICK_UP_DOWN &&
                    ac->m_Params[0] != REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT) {
                    switch (ac->m_RepeatLvKey) {
                    case BTLPAD_A:
                        m_Key->setAnimeFrame(0.0f, 0);
                        m_Mash->setAnimeFrame(0.0f, 0);
                        break;
                    case BTLPAD_B:
                        m_Key->setAnimeFrame(1.0f, 0);
                        m_Mash->setAnimeFrame(0.0f, 0);
                        break;
                    case BTLPAD_Y:
                        m_Key->setAnimeFrame(2.0f, 0);
                        m_Mash->setAnimeFrame(0.0f, 0);
                        break;
                    case BTLPAD_X:
                        m_Key->setAnimeFrame(3.0f, 0);
                        m_Mash->setAnimeFrame(0.0f, 0);
                        break;
                    case BTLPAD_TRIGGERLEFT:
                        m_Key->setAnimeFrame(4.0f, 0);
                        m_Mash->setAnimeFrame(1.0f, 0);
                        break;
                    case BTLPAD_TRIGGERRIGHT:
                        m_Key->setAnimeFrame(5.0f, 0);
                        m_Mash->setAnimeFrame(1.0f, 0);
                        break;
                    default:
                        m_Key->setAnimeFrame(6.0f, 0);
                        m_Mash->setAnimeFrame(0.0f, 0);
                        break;
                    }
                }
                switch (ac->m_Params[0]) {
                case REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT:
                    if (ac->m_Timer <= AC_STEP_HOLD) {
                        m_Stick->changeAnime("AC_Parts_Stick_LR_Mash", 1, 0, 0.0f);
                        if (m_KeyGlow > 0.0f) {
                            m_Stick->changeAnime("AC_Parts_Stick_Glow", 10, 0, 0.0f);
                        } else {
                            m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 10, 0, 0.0f);
                        }
                        m_Stick->show();
                        m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                        m_Mash->setAnimeFrame(3.0f, 0);
                        m_Mash->show();
                        if (m_PrevCount != ac->m_RepeatLvCount) {
                            snd::se::Play("push", "SE_BTL_SYS_TYUR_Stick_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    } else {
                        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                        m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 10, 0, 0.0f);
                        m_Mash->hide();
                    }
                    break;
                case REPEAT_DLY_LV_KEY_A:
                    if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                        if (ac->m_RepeatLvFull != -1) {
                            if (m_KeyGlow > 0.0f) {
                                m_Key->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                                m_Key->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                            } else {
                                m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                                m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                            }
                        } else {
                            m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                            m_Key->changeAnime("AC_Parts_Key_Dark", 10, 0, 0.0f);
                        }
                    } else if (ac->m_Timer <= AC_STEP_HOLD) {
                        m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                        if (m_KeyGlow > 0.0f) {
                            m_Key->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                        } else {
                            m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                        }
                        m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                        m_Mash->show();
                        if (m_PrevCount != ac->m_RepeatLvCount) {
                            snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                    m_Key->show();
                    break;
                case REPEAT_DLY_LV_KEY_STICK_FLICK:
                    if (ac->m_Timer <= AC_STEP_HOLD) {
                        m_Stick->changeAnime("AC_Parts_Stick_Left_Mash", 1, 0, 0.0f);
                        if (m_KeyGlow > 0.0f) {
                            m_Stick->changeAnime("AC_Parts_Stick_Glow", 10, 0, 0.0f);
                        } else {
                            m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 10, 0, 0.0f);
                        }
                        m_Stick->show();
                        m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                        m_Mash->setAnimeFrame(3.0f, 0);
                        m_Mash->show();
                    } else {
                        m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                        m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 10, 0, 0.0f);
                        m_Mash->hide();
                    }
                    break;
                default:
                    m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    if (m_KeyGlow > 0.0f) {
                        m_Key->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                    } else {
                        m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    }
                    m_Key->show();
                    m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                    m_Mash->show();
                    if (m_PrevCount != ac->m_RepeatLvCount) {
                        snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    break;
                }
                break;
            case REPEAT_DLY_LV_KEY_A_B:
                if (ac->m_Timer <= AC_STEP_HOLD) {
                    m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key->setAnimeFrame(0.0f, 0);
                    if (m_KeyGlow > 0.0f) {
                        m_Key->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                    } else {
                        m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    }
                    m_Key->show();
                    m_Key2->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key2->setAnimeFrame(1.0f, 0);
                    if (m_Key2Glow > 0.0f) {
                        m_Key2->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                    } else {
                        m_Key2->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    }
                    m_Key2->show();
                    m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                    m_Mash->setAnimeFrame(2.0f, 0);
                    m_Mash->show();
                    if (m_PrevCount != ac->m_RepeatLvCount) {
                        snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    m_Key2->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key2->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    m_Mash->hide();
                }
                break;
            case REPEAT_DLY_LV_KEY_L_R:
                if (ac->m_Timer <= AC_STEP_HOLD) {
                    m_Key->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key->setAnimeFrame(4.0f, 0);
                    if (m_KeyGlow > 0.0f) {
                        m_Key->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                    } else {
                        m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    }
                    m_Key->show();
                    m_Key2->changeAnime("AC_Parts_Key_Mash", 1, 0, 0.0f);
                    m_Key2->setAnimeFrame(5.0f, 0);
                    if (m_Key2Glow > 0.0f) {
                        m_Key2->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                    } else {
                        m_Key2->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    }
                    m_Key2->show();
                    m_Mash->changeAnime("AC_Parts_Mash_Loop", 1, 0, 0.0f);
                    m_Mash->setAnimeFrame(2.0f, 0);
                    m_Mash->show();
                    if (m_PrevCount != ac->m_RepeatLvCount) {
                        snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else {
                    m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    m_Key2->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Key2->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                    m_Mash->hide();
                }
                break;
            }
            m_PrevCount = ac->m_RepeatLvCount;

            f32 gauge = ac->m_RepeatLvGauge / 100.0f;
            if (gauge <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT) {
                if (m_Sounds[0].isValid()) {
                    snd::se::Stop(m_Sounds[0], snd::Fade(0.0f));
                }
                if (m_Sounds[1].isValid()) {
                    snd::se::Stop(m_Sounds[1], snd::Fade(0.0f));
                }
                if (m_Sounds[3].isValid()) {
                    snd::se::Stop(m_Sounds[3], snd::Fade(0.0f));
                }
            } else {
                if (!m_Sounds[0].isValid()) {
                    m_Sounds[0] = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (m_Sounds[0].isValid()) {
                    snd::se::SetPitch(m_Sounds[0], gauge, snd::Fade(0.0f));
                }
                if (!m_Sounds[1].isValid()) {
                    if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT) {
                        m_Sounds[1] =
                            ac->m_Unit->getBodyParts()->playSe("SE_BTL_TYUR_Slap_Charge_lp", 0.0f, 1.0f, 0.0f);
                    } else if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                        m_Sounds[1] =
                            ac->m_Unit->getBodyParts()->playSe("SE_BTL_TYUR_Confuse_Charge_lp", 0.0f, 1.0f, 0.0f);
                    }
                }
                if (m_Sounds[1].isValid()) {
                    snd::se::SetPitch(m_Sounds[1], gauge, snd::Fade(0.0f));
                }
            }

            if (ac->m_Result == ac::ACSTATUS_WAIT) {
                if (!m_Sounds[2].isValid()) {
                    if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT) {
                        m_Sounds[2] =
                            ac->m_Unit->getBodyParts()->playSe("V_BTL_TYUR_Slap_Charge_lp", 0.0f, 1.0f, 0.0f);
                    } else if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                        m_Sounds[2] =
                            ac->m_Unit->getBodyParts()->playSe("V_BTL_TYUR_Slap_Charge_lp", 0.0f, 1.0f, 0.0f);
                    }
                    if (m_Sounds[2].isValid()) {
                        snd::se::SetVolume(m_Sounds[2], 0.0f, snd::Fade(0.0f));
                        m_ChargeVoiceTime = 0.0f;
                    }
                }
                if (m_Sounds[2].isValid()) {
                    snd::se::SetPitch(m_Sounds[2], gauge * 0.5f, snd::Fade(0.0f));
                    f32 vol = IntplValue(0.3f, 1.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(gauge * 100.0f), 100,
                                         false);
                    if (gauge > 0.0f && ac->m_RepeatLvPressed) {
                        snd::se::SetVolume(m_Sounds[2], vol, snd::Fade(0.0f));
                        m_ChargeVoiceTime = 0.0f;
                    } else {
                        m_ChargeVoiceTime += pouch::g_PouchData->fieldTimeStep;
                        if (m_ChargeVoiceTime > 8.0f) {
                            snd::se::SetVolume(m_Sounds[2], 0.0f, snd::Fade(200.0f));
                        }
                    }
                }
                if (!m_Sounds[3].isValid()) {
                    if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_L_R) {
                        m_Sounds[3] =
                            ac->m_Unit->getBodyParts()->playSe("V_BTL_YOSB_Charge_lp", 0.0f, 1.0f, 0.0f);
                    }
                    if (m_Sounds[3].isValid()) {
                        snd::se::SetVolume(m_Sounds[3], 0.0f, snd::Fade(0.0f));
                        m_ChargeVoiceTime2 = 0.0f;
                    }
                }
                if (m_Sounds[3].isValid()) {
                    f32 vol = IntplValue(0.3f, 1.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(gauge * 100.0f), 100,
                                         false);
                    if (gauge > 0.0f && ac->m_RepeatLvPressed) {
                        snd::se::SetVolume(m_Sounds[3], vol, snd::Fade(0.0f));
                        m_ChargeVoiceTime2 = 0.0f;
                    } else {
                        m_ChargeVoiceTime2 += pouch::g_PouchData->fieldTimeStep;
                        if (m_ChargeVoiceTime2 > 8.0f) {
                            snd::se::SetVolume(m_Sounds[3], 0.0f, snd::Fade(200.0f));
                        }
                    }
                }
            } else if (m_Sounds[2].isValid()) {
                snd::se::Stop(m_Sounds[2], snd::Fade(0.0f));
            }

            if (ac->m_RepeatLvFull == -1) {
                m_Gauge->setAnimeFrame(0.0f, 5);
                m_Gauge->setAnimeFrame(0.0f, 6);
                m_Gauge->setAnimeFrame(0.0f, 7);
                m_Gauge->setAnimeFrame(0.0f, 8);
                m_Gauge->setAnimeFrame(100.0f - gauge * 100.0f, 9);
                m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
                m_Star->changeAnime("AC_Parts_Redstar_On", 1, 0, 0.0f);
            } else {
                m_Gauge->setAnimeFrame(100.0f, 9);
                if (ac->m_RepeatLvFull == 1) {
                    if (gauge >= 1.0f) {
                        if (std::strcmp(m_Gauge->getAnimeName(8), "AC_Gauge_Meter_Max") != 0) {
                            snd::se::Play("max", "SE_BTL_SYS_Gauge_Max", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        m_Gauge->changeAnime("AC_Gauge_Meter_Max", 8, 0, 0.0f);
                        m_Gauge->setAnimeSpeed(1.0f, 8);
                    } else {
                        m_Gauge->changeAnime("AC_Gauge_Meter_Up3", 8, 0, 0.0f);
                        m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 10, 0, 0.0f);
                    }
                }

                s32 p1 = ac->m_GaugeParams[0];
                s32 p2 = ac->m_GaugeParams[1];
                s32 levels;
                s32 p3;
                if (p2 > p1) {
                    p3 = ac->m_GaugeParams[2];
                    if (p3 > p2) {
                        levels = (ac->m_GaugeParams[3] > p3) ? 4 : 3;
                    } else {
                        levels = 2;
                    }
                } else {
                    levels = 1;
                    p3 = 100;
                }
                if (m_KeyGlow > 0.0f || m_Key2Glow > 0.0f) {
                    if (std::strcmp(m_Gauge->getAnimeName(8), "AC_Gauge_Meter_Max") != 0) {
                        m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 10, 0, 0.0f);
                    } else {
                        m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
                    }
                } else {
                    m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
                }

                switch (levels) {
                case 1:
                    m_Gauge->setAnimeFrame(0.0f, 0);
                    m_Gauge->setAnimeFrame(0.0f, 11);
                    m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                    break;
                case 2: {
                    f32 t1 = static_cast<f32>(p1) / 100.0f;
                    m_Gauge->setAnimeFrame(1.0f, 0);
                    m_Gauge->setAnimeFrame(0.0f, 5);
                    m_Gauge->setAnimeFrame(0.0f, 6);
                    m_Gauge->setAnimeFrame(t1 * 100.0f, 2);
                    if (gauge < t1) {
                        m_Gauge->setAnimeFrame(0.0f, 11);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                    } else {
                        m_Gauge->setAnimeFrame(1.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                    }
                    break;
                }
                case 3: {
                    f32 t1 = static_cast<f32>(p1) / 100.0f;
                    f32 t2 = static_cast<f32>(p2) / 100.0f;
                    m_Gauge->setAnimeFrame(2.0f, 0);
                    m_Gauge->setAnimeFrame(0.0f, 5);
                    m_Gauge->setAnimeFrame(0.0f, 6);
                    m_Gauge->setAnimeFrame(0.0f, 7);
                    m_Gauge->setAnimeFrame(t1 * 100.0f, 2);
                    m_Gauge->setAnimeFrame(t2 * 100.0f, 3);
                    if (gauge < t1) {
                        m_Gauge->setAnimeFrame(0.0f, 11);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                    } else if (gauge < t2) {
                        m_Gauge->setAnimeFrame(1.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                        if (m_PrevGaugeValue < t1) {
                            snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    } else {
                        m_Gauge->setAnimeFrame(2.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(t2 * 100.0f, 6);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 7);
                    }
                    break;
                }
                case 4: {
                    f32 t1 = static_cast<f32>(p1) / 100.0f;
                    f32 t2 = static_cast<f32>(p2) / 100.0f;
                    f32 t3 = static_cast<f32>(p3) / 100.0f;
                    m_Gauge->setAnimeFrame(3.0f, 0);
                    m_Gauge->setAnimeFrame(0.0f, 5);
                    m_Gauge->setAnimeFrame(0.0f, 6);
                    m_Gauge->setAnimeFrame(0.0f, 7);
                    if (!(ac->m_RepeatLvFull != 0 && gauge >= 1.0f)) {
                        m_Gauge->setAnimeFrame(0.0f, 8);
                    }
                    m_Gauge->setAnimeFrame(t1 * 100.0f, 2);
                    m_Gauge->setAnimeFrame(t2 * 100.0f, 3);
                    m_Gauge->setAnimeFrame(t3 * 100.0f, 4);
                    if (gauge < t1) {
                        m_Gauge->setAnimeFrame(0.0f, 11);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 5);
                    } else if (gauge < t2) {
                        m_Gauge->setAnimeFrame(1.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 6);
                        if (m_PrevGaugeValue < t1) {
                            snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
                            if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_A &&
                                !(ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY)) {
                                PartyUnit(g_BattleWork)->getBodyParts()->playSe("SE_BTL_BOMB_Sugo_Lv1",
                                                                                0.0f, 1.0f, 0.0f);
                            }
                        }
                    } else if (gauge < t3) {
                        m_Gauge->setAnimeFrame(2.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(t2 * 100.0f, 6);
                        m_Gauge->setAnimeFrame(gauge * 100.0f, 7);
                        if (m_PrevGaugeValue < t2) {
                            snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
                            if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_A &&
                                !(ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY)) {
                                PartyUnit(g_BattleWork)->getBodyParts()->playSe("SE_BTL_BOMB_Sugo_Lv2",
                                                                                0.0f, 1.0f, 0.0f);
                            }
                        }
                    } else {
                        m_Gauge->setAnimeFrame(3.0f, 11);
                        m_Gauge->setAnimeFrame(t1 * 100.0f + 1.0f, 5);
                        m_Gauge->setAnimeFrame(t2 * 100.0f, 6);
                        m_Gauge->setAnimeFrame(t3 * 100.0f, 7);
                        if (!(ac->m_RepeatLvFull != 0 && gauge >= 1.0f)) {
                            m_Gauge->setAnimeFrame(gauge * 100.0f, 8);
                        }
                        // FAKE: branch weights, for the order of the original's code.
                        if (__builtin_expect_with_probability(m_PrevGaugeValue < 1.0f, 1, 0.9) &&
                            __builtin_expect_with_probability(gauge >= 1.0f, 1, 0.9)) {
                            if (ac->m_Params[0] == REPEAT_DLY_LV_KEY_A &&
                                !(ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY)) {
                                PartyUnit(g_BattleWork)->getBodyParts()->playSe("SE_BTL_BOMB_Sugo_Max",
                                                                                0.0f, 1.0f, 0.0f);
                            }
                        }
                    }
                    break;
                }
                }
                if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                    m_Gauge->setText("AC_TYUR3_Percent", 0, m_PercentText, 0x100, "Txt_0",
                                     TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                    m_Gauge->setText("AC_TYUR3_Percent", 100, m_PercentText, 0x100, "Txt_100",
                                     TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                    m_Star->show();
                }
                m_Star->changeAnime("AC_Parts_Redstar_Off", 1, 0, 0.0f);
            }
            m_Gauge->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            m_Gauge->show();
            m_PrevGaugeValue = gauge;
            if (ac->m_Result == 0 || ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();  // the result is not used, in the original too
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIRepeatDlyLv::show() {}

/** Hides the display and stops its sound. */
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

/** Opens the display when the command starts. */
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
        // The meter for the kind of input.
        switch (ac->m_Params[0]) {
        case REPEAT_DLY_LV_KEY_A:
            if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                m_Gauge->changeAnime("AC_Gauge_Meter_TYUR3", 1, 0, 0.0f);
            } else {
                m_Gauge->changeAnime("AC_Gauge_Meter_Key", 1, 0, 0.0f);
            }
            break;
        case REPEAT_DLY_LV_KEY_STICK_FLICK:
        case REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT:
            m_Gauge->changeAnime("AC_Gauge_Meter_Stick", 1, 0, 0.0f);
            break;
        case REPEAT_DLY_LV_KEY_A_B:
            m_Gauge->changeAnime("AC_Gauge_Meter_Key_AB", 1, 0, 0.0f);
            break;
        case REPEAT_DLY_LV_KEY_L_R:
            m_Gauge->changeAnime("AC_Gauge_Meter_Key_LR", 1, 0, 0.0f);
            break;
        default:
            m_Gauge->changeAnime("AC_Gauge_Meter_Key2", 1, 0, 0.0f);
            break;
        }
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
        case REPEAT_DLY_LV_KEY_A:
            m_Gauge->setFollow("Lct_Key", m_Key, false);
            m_Gauge->setFollow("Lct_Mash", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            if (ac->m_Flag & ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                m_Gauge->setFollow("Lct_Redstar", m_Star, false);
            }
            break;
        case REPEAT_DLY_LV_KEY_STICK_FLICK:
        case REPEAT_DLY_LV_KEY_STICK_LEFT_RIGHT:
            m_Gauge->setFollow("Lct_Stick", m_Stick, false);
            m_Gauge->setFollow("Lct_Mash", m_Mash, false);
            m_Gauge->setFollow("Point_Meter1", m_Check, false);
            break;
        case REPEAT_DLY_LV_KEY_A_B:
            m_Gauge->setFollow("Lct_Key_B", m_Key, false);
            m_Gauge->setFollow("Lct_Key_A", m_Key2, false);
            m_Gauge->setFollow("Lct_Mash_AB", m_Mash, false);
            break;
        case REPEAT_DLY_LV_KEY_L_R:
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

/** Once the layouts are loaded, creates their locators and hides them. */
void UIRepeatDlyLv::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Key2->isReady() &&
        m_Mash->isReady() && m_Stick->isReady() && m_Check->isReady() && m_Star->isReady()) {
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

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIRepeatDlyLv::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
