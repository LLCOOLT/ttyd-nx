// The levelled mashed-button (with the stick flick) action command (unit ui/hud, entry 4 of the action command table at
// 0x7100ecefe0).

#include <algorithm>
#include <cmath>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_repeat_dly_lv.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100471bec
template <>
UIRepeatDlyLv* Manager::getUI<UIRepeatDlyLv>() {
    return DynamicCast<UIRepeatDlyLv>(m_UIs[UI_INDEX_REPEAT_DLY_LV].get());
}

}  // namespace ui

namespace ac {

namespace {

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100471250
s32 RepeatDlyLvMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->start();
        ac->m_ResultAC = 0;
        ac->m_Result = 1;
        ACWork* cur = g_BattleWork->m_AC;
        cur->m_RepeatLvMode = 1;
        cur->m_RepeatLvWaitKey = 0;
        switch (cur->m_Params[0]) {
        case 2:
            cur->m_RepeatLvKey = BTLPAD_B;
            cur->m_RepeatLvKeys[0] = BTLPAD_B;
            cur->m_RepeatLvKeys[1] = BTLPAD_B;
            break;
        case 3:
            cur->m_RepeatLvKey = BTLPAD_X;
            cur->m_RepeatLvKeys[0] = BTLPAD_X;
            cur->m_RepeatLvKeys[1] = BTLPAD_X;
            break;
        case 4:
            cur->m_RepeatLvKey = BTLPAD_Y;
            cur->m_RepeatLvKeys[0] = BTLPAD_Y;
            cur->m_RepeatLvKeys[1] = BTLPAD_Y;
            break;
        case 5:
            cur->m_RepeatLvKey = BTLPAD_TRIGGERRIGHT;
            cur->m_RepeatLvKeys[0] = BTLPAD_TRIGGERRIGHT;
            cur->m_RepeatLvKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case 11:
            cur->m_RepeatLvKey = BTLPAD_A;
            cur->m_RepeatLvKeys[0] = BTLPAD_A;
            cur->m_RepeatLvKeys[1] = BTLPAD_B;
            break;
        case 12:
            cur->m_RepeatLvKey = BTLPAD_X;
            cur->m_RepeatLvKeys[0] = BTLPAD_X;
            cur->m_RepeatLvKeys[1] = BTLPAD_Y;
            break;
        case 13:
            cur->m_RepeatLvKey = BTLPAD_STICK_UP;
            cur->m_RepeatLvKeys[0] = BTLPAD_STICK_UP;
            cur->m_RepeatLvKeys[1] = BTLPAD_STICK_DOWN;
            break;
        case 14:
            cur->m_RepeatLvKey = BTLPAD_STICK_LEFT;
            cur->m_RepeatLvKeys[0] = BTLPAD_STICK_LEFT;
            cur->m_RepeatLvKeys[1] = BTLPAD_STICK_RIGHT;
            break;
        case 15:
            cur->m_RepeatLvKey = BTLPAD_TRIGGERLEFT;
            cur->m_RepeatLvKeys[0] = BTLPAD_TRIGGERLEFT;
            cur->m_RepeatLvKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case 7:
            cur->m_RepeatLvWaitKey = BTLPAD_A;
            cur->m_RepeatLvMode = 0;
            cur->m_RepeatLvKey = BTLPAD_STICK_LEFT;
            cur->m_RepeatLvKeys[0] = BTLPAD_STICK_LEFT;
            cur->m_RepeatLvKeys[1] = BTLPAD_STICK_LEFT;
            break;
        default:
            cur->m_RepeatLvKey = BTLPAD_A;
            cur->m_RepeatLvKeys[0] = BTLPAD_A;
            cur->m_RepeatLvKeys[1] = BTLPAD_A;
            break;
        }
        cur->m_RepeatLvGraceTime = 0.0f;
        cur->m_RepeatLvLevel = 0;
        cur->m_RepeatLvGauge = 0.0f;
        cur->m_RepeatLvCount = 0;
        cur->m_RepeatLvMaxLevel = cur->m_Params[2];
        cur->m_RepeatLvFillBase = cur->m_Params[3];
        cur->m_RepeatLvStepSize = cur->m_Params[5];
        cur->m_RepeatLvTimeLeft = static_cast<f32>(cur->m_Params[1]);
        cur->m_RepeatLvDecay = static_cast<f32>(cur->m_Params[4]) * 0.01f;
        if (cur->m_AutoSuccessCount > 0) {
            cur->m_AutoSuccessCount--;
            cur->m_RepeatLvFull = 1;
        } else {
            cur->m_RepeatLvFull = 0;
        }
        cur->m_OutputParams[0] = 0;
        cur->m_OutputParams[1] = 0;
        cur->m_OutputParams[2] = 0;
        ac->m_Timer = 99;
        return 1;
    }
    case 100: {
        if (!(ac->m_Flags & AC_FLAG_AUTO) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_RepeatLvWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvWaitKey)) {
                ac->m_RepeatLvGraceTime += FrameStep();
                if (ac->m_RepeatLvGraceTime >= 150.0f) {
                    ac->m_OutputParams[2] = 0;
                    ac->m_ResultAC = 2;
                    ac->m_Result = (ac->m_Result & ~3) | AC_RESULT_SUCCESS;
                    ac->m_Timer = 1002;
                }
                return 1;
            }
        }
        ac->m_OutputParams[0] = 1;
        ac->m_Timer = 1000;
    }
        // fallthrough
    case 1000: {
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Flags & AC_FLAG_DELAY) {
                ac->m_Delay -= FrameStep();
                if (ac->m_Delay >= 0.0f) {
                    return 1;
                }
            }
            ac->m_Result = (ac->m_Result & ~3) | AC_RESULT_SUCCESS;
            if (ac->m_RepeatLvStepSize == 0) {
                ac->m_RepeatLvStepSize = 100;
            }
            s32 val = 0;
            if (ac->m_Params[6] != 0) {
                std::uniform_int_distribution<s32> dist(0, std::abs(ac->m_Params[6]) - 1);
                val = dist(math::g_RandomEngine);
            }
            ac->m_RepeatLvLevel = 0;
            if (val < 1) {
                ac->m_RepeatLvLevel = (ac->m_Flag & 0x40) ? 1 : 0;
            } else {
                while (val > 0) {
                    val -= ac->m_RepeatLvStepSize;
                    ac->m_RepeatLvLevel++;
                }
                if (ac->m_RepeatLvFull != 0 && !(ac->m_Flag & 1)) {
                    ac->m_RepeatLvLevel++;
                }
            }
            ac->m_OutputParams[1] = val < 1 ? 0 : val;
            ac->m_OutputParams[2] = ac->m_RepeatLvLevel;
            ac->m_ResultCountAC++;
            if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) &&
                g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->isReady()) {
                ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
            }
            ac->m_Timer = 1002;
            return 0;
        }

        s32 type = ac->m_Params[0];
        s32 count = ac->m_RepeatLvCount;
        if (type >= 11 && type <= 15) {
            if (count < 1) {
                ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
            } else if ((count & 1) == 0) {
                ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
            } else if (ac->m_RepeatLvLastKey != ac->m_RepeatLvKeys[1]) {
                ac->m_RepeatLvKey = ac->m_RepeatLvLastKey;
            }
        }

        bool pressed = false;
        if (ac->m_RepeatLvMode != 0) {
            if (ac->m_Flag & 0x20) {
                if (count == 0) {
                    if (g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvKey) {
                        ac->m_RepeatLvCount = count + 1;
                        pressed = true;
                    }
                } else if (g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvKeys[0]) {
                    ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[0];
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                    ac->m_RepeatLvCount = count + 1;
                    pressed = true;
                } else if (g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvKeys[1]) {
                    ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[1];
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                    ac->m_RepeatLvCount = count + 1;
                    pressed = true;
                }
            } else {
                if (count == 0) {
                    if (g_BtlPads[0].m_Trigger[0] & ac->m_RepeatLvKey) {
                        ac->m_RepeatLvCount = count + 1;
                        pressed = true;
                    }
                } else if (g_BtlPads[0].m_Trigger[0] & ac->m_RepeatLvKeys[0]) {
                    ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[0];
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                    ac->m_RepeatLvCount = count + 1;
                    pressed = true;
                } else if (g_BtlPads[0].m_Trigger[0] & ac->m_RepeatLvKeys[1]) {
                    ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[1];
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                    ac->m_RepeatLvCount = count + 1;
                    pressed = true;
                }
            }
        } else {
            if (g_BtlPads[0].m_Up[0] & ac->m_RepeatLvKey) {
                if (type == 7) {
                    snd::se::Play("flick", "SE_BTL_SYS_NOKT_Stick_Flick", snd::Fade(0.0f), 0.0f, 1.0f, 0,
                                  0x10001, 0);
                }
                ac->m_RepeatLvCount++;
                pressed = true;
            }
        }
        ac->m_RepeatLvPressed = pressed;

        f32 remaining = FrameStep();
        if (remaining > 0.0f) {
            do {
                f32 step = std::fmin(remaining, 1.0f);
                if (ac->m_RepeatLvFull == -1) {
                    f32 g = ac->m_RepeatLvGauge + step * (ac->m_RepeatLvDecay * -1.5f);
                    ac->m_RepeatLvGauge = g;
                    if (g <= 0.0f) {
                        ac->m_RepeatLvGauge = 0.0f;
                        ac->m_RepeatLvFull = 0;
                    }
                } else if (ac->m_RepeatLvFull == 0) {
                    f32 g = ac->m_RepeatLvGauge;
                    if (pressed) {
                        g += step * (static_cast<f32>(ac->m_RepeatLvFillBase) * 0.4f);
                    }
                    if (g >= 100.0f) {
                        ac->m_RepeatLvGauge = 100.0f;
                        ac->m_RepeatLvFull = 1;
                        if (ac->m_Flag & 0x20) {
                            ac->m_RepeatLvFull = -1;
                            ac->m_ResultAC = 5;
                        }
                    } else {
                        g -= step * ac->m_RepeatLvDecay;
                        ac->m_RepeatLvGauge = g;
                        if (g <= 0.0f) {
                            ac->m_RepeatLvGauge = 0.0f;
                        }
                    }
                }
                remaining -= step;
            } while (remaining > 0.0f);
        }

        s32 gaugeInt = static_cast<s32>(ac->m_RepeatLvGauge);
        ac->m_OutputParams[1] = gaugeInt;
        if (ac->m_RepeatLvStepSize == 0) {
            ac->m_RepeatLvStepSize = 100;
        }
        ac->m_RepeatLvLevel = 0;
        if (gaugeInt >= 1) {
            s32 rem = gaugeInt;
            while (rem > 0) {
                rem -= ac->m_RepeatLvStepSize;
                ac->m_RepeatLvLevel++;
            }
        } else {
            ac->m_RepeatLvLevel = (ac->m_Flag & 0x40) ? 1 : 0;
        }
        if (ac->m_RepeatLvFull != 0 && !(ac->m_Flag & 1)) {
            ac->m_RepeatLvLevel++;
        }
        ac->m_OutputParams[2] = ac->m_RepeatLvLevel;
        if (ac->m_RepeatLvWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvWaitKey)) {
            ac->m_RepeatLvTimeLeft = 0.0f;
        }
        if (ac->m_RepeatLvTimeLeft > 0.0f) {
            ac->m_RepeatLvTimeLeft = std::fmax(ac->m_RepeatLvTimeLeft - FrameStep(), 0.0f);
            return 1;
        }
        if (ac->m_RepeatLvGauge >= static_cast<f32>(ac->m_Params[6])) {
            ac->m_Result = (ac->m_Result & ~3) | AC_RESULT_SUCCESS;
            ac->m_ResultAC = ac->m_RepeatLvGauge >= 100.0f ? 5 : 3;
        } else {
            ac->m_Result &= ~3;
            ac->m_ResultAC = ((ac->m_Flag & 0x20) && ac->m_RepeatLvGauge <= 0.0f) ? 4 : 2;
        }
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) &&
            g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->isReady()) {
            ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
        }
        ac->m_Timer = 1002;
        return 1;
    }
    case 1002:
        ac->m_RepeatLvEndWait = 30.0f;
        ac->m_Timer = 1003;
        return 1;
    case 1003:
        ac->m_RepeatLvEndWait -= FrameStep();
        if (ac->m_RepeatLvEndWait > 0.0f) {
            return 1;
        }
        {
            ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
            ac->m_Timer = 1004;
        }
        return 1;
    case 1004:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 1;
    default:
        return 1;
    }
}

// The command's result (ACWork::m_Result).
// 0x7100471d90
s32 RepeatDlyLvResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command; a unit playing it itself closes its display first.
// 0x7100471cf0
void RepeatDlyLvStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->isReady()) {
            ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
        }
    }
    ac->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
