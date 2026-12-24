// The levelled mashed-button (with the stick flick) action command (entry 4 of the action command table).

#include <algorithm>
#include <cmath>
#include <random>

#include "fake.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_repeat_dly_lv.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIRepeatDlyLv* Manager::getUI<UIRepeatDlyLv>() {
    return DynamicCast<UIRepeatDlyLv>(m_UIs[UI_INDEX_REPEAT_DLY_LV].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 REPEAT_LV_STEP_MASH = 1000;  // presses fill the gauge
const s32 REPEAT_LV_STEP_STOP = 1002;  // keeps the display up for a while
const s32 REPEAT_LV_STEP_CLOSE_WAIT = 1003;  // then closes it
const s32 REPEAT_LV_STEP_CLOSED = 1004;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

void RepeatDlyLvStop();

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [0] ACBUTTONTYPE_*
 * [1] the frames the command lasts
 * [2] the number of levels (for the display)
 * [3] the rise for a press (0.4 of it counts)
 * [4] the gauge's fall a frame, in hundredths
 * [5] how much of the gauge makes a level
 * [6] how full it must be for a success
 */
s32 RepeatDlyLvMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case AC_STEP_INIT: {
        g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->start();
        ac->m_ResultAC = ACRESULT_NONE;
        ac->m_Result = ACSTATUS_WAIT;
        ACWork* cur = g_BattleWork->m_AC;
        cur->m_RepeatLvMode = 1;
        cur->m_RepeatLvWaitKey = 0;
        switch (cur->m_Params[0]) {
        case ACBUTTONTYPE_B:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_B;
            break;
        case ACBUTTONTYPE_X:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_X;
            break;
        case ACBUTTONTYPE_Y:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_Y;
            break;
        case ACBUTTONTYPE_R:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case ACBUTTONTYPE_ALTERNATE_A_B:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = BTLPAD_A;
            cur->m_RepeatLvKeys[1] = BTLPAD_B;
            break;
        case ACBUTTONTYPE_ALTERNATE_X_Y:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = BTLPAD_X;
            cur->m_RepeatLvKeys[1] = BTLPAD_Y;
            break;
        case ACBUTTONTYPE_ALTERNATE_U_D:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = BTLPAD_STICK_UP;
            cur->m_RepeatLvKeys[1] = BTLPAD_STICK_DOWN;
            break;
        case ACBUTTONTYPE_ALTERNATE_L_R:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = BTLPAD_STICK_LEFT;
            cur->m_RepeatLvKeys[1] = BTLPAD_STICK_RIGHT;
            break;
        case ACBUTTONTYPE_ALTERNATE_LR_TRIGGER:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = BTLPAD_TRIGGERLEFT;
            cur->m_RepeatLvKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case ACBUTTONTYPE_STICK_LEFT_KEEP_A:
            cur->m_RepeatLvWaitKey = BTLPAD_A;
            // fallthrough
        case ACBUTTONTYPE_STICK_LEFT_RELEASE:
            cur->m_RepeatLvMode = 0;
            // fallthrough
        case ACBUTTONTYPE_STICK_LEFT:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_STICK_LEFT;
            break;
        default:
            cur->m_RepeatLvKey = cur->m_RepeatLvKeys[0] = cur->m_RepeatLvKeys[1] = BTLPAD_A;
            break;
        }
        cur->m_RepeatLvGraceTime = 0.0f;
        cur->m_RepeatLvLevel = 0;
        cur->m_RepeatLvGauge = 0.0f;
        cur->m_RepeatLvCount = 0;
        cur->m_RepeatLvTimeLeft = static_cast<f32>(cur->m_Params[1]);
        cur->m_RepeatLvMaxLevel = cur->m_Params[2];
        cur->m_RepeatLvFillBase = cur->m_Params[3];
        cur->m_RepeatLvDecay = static_cast<f32>(cur->m_Params[4]) * 0.01f;
        cur->m_RepeatLvStepSize = cur->m_Params[5];
        if (cur->m_AutoSuccessCount > 0) {
            cur->m_AutoSuccessCount--;
            cur->m_RepeatLvFull = 1;
        } else {
            cur->m_RepeatLvFull = 0;
        }
        cur->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_POWER] = 0;
        cur->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE] = 0;
        cur->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_INPUT_START] = 0;
        ac->m_Timer = AC_STEP_READY;
        return 1;
    }
    case AC_STEP_START: {
        if (!(ac->m_Flags & ACPROPERTY_CONFUSE_ACT) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_RepeatLvWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvWaitKey)) {
                ac->m_RepeatLvGraceTime += FrameStep();
                if (ac->m_RepeatLvGraceTime >= 150.0f) {
                    ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_POWER] = 0;
                    ac->m_ResultAC = ACRESULT_FAILED_LATE;
                    ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
                    ac->m_Timer = REPEAT_LV_STEP_STOP;
                }
                return 1;
            }
        }
        ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_INPUT_START] = 1;
        ac->m_Timer = REPEAT_LV_STEP_MASH;
    }
        // fallthrough
    case REPEAT_LV_STEP_MASH: {
        if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Flags & ACPROPERTY_CONFUSE_ACT_WAIT) {
                ac->m_Delay -= FrameStep();
                if (ac->m_Delay >= 0.0f) {
                    return 1;
                }
            }
            ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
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
                if (ac->m_Flag & ACFLAG_REPEATEDLY_LV_NOBUTTON_LV_1) {
                    ac->m_RepeatLvLevel = 1;
                }
            } else {
                while (val > 0) {
                    val -= ac->m_RepeatLvStepSize;
                    ac->m_RepeatLvLevel++;
                }
            }
            if (ac->m_RepeatLvFull != 0 && !(ac->m_Flag & ACFLAG_REPEATEDLY_LV_NO_100_PLUS)) {
                ac->m_RepeatLvLevel++;
            }
            ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_POWER] = ac->m_RepeatLvLevel;
            ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE] = val;
            ac->m_ResultCountAC++;
            RepeatDlyLvStop();
            return 0;
        }

        s32 type = ac->m_Params[0];
        bool first = false;
        if (type >= 11 && type <= 15) {
            s32 count = ac->m_RepeatLvCount;
            if (count < 1) {
                first = true;
            } else if (count & 1) {
                if (ac->m_RepeatLvLastKey != ac->m_RepeatLvKeys[0]) {
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                } else {
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                }
            } else {
                if (ac->m_RepeatLvLastKey != ac->m_RepeatLvKeys[0]) {
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                } else {
                    ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                }
            }
        }

        bool pressed = false;
        if (ac->m_RepeatLvMode != 0) {
            if (ac->m_Flag & ACFLAG_REPEATEDLY_LV_BUTTONTYPE_NOWKEY) {
                if (first) {
                    if (ac->m_RepeatLvKeys[0] & g_BtlPads[0].m_Hold[0]) {
                        pressed = true;
                        ac->m_RepeatLvCount++;
                        ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[0];
                        ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                    } else if (ac->m_RepeatLvKeys[1] & g_BtlPads[0].m_Hold[0]) {
                        pressed = true;
                        ac->m_RepeatLvCount++;
                        ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[1];
                        ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                    }
                } else if (ac->m_RepeatLvKey & g_BtlPads[0].m_Hold[0]) {
                    ac->m_RepeatLvCount++;
                    pressed = true;
                }
            } else {
                if (first) {
                    if (ac->m_RepeatLvKeys[0] & g_BtlPads[0].m_Trigger[0]) {
                        pressed = true;
                        ac->m_RepeatLvCount++;
                        ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[0];
                        ac->m_RepeatLvKey = ac->m_RepeatLvKeys[0];
                    } else if (ac->m_RepeatLvKeys[1] & g_BtlPads[0].m_Trigger[0]) {
                        pressed = true;
                        ac->m_RepeatLvCount++;
                        ac->m_RepeatLvLastKey = ac->m_RepeatLvKeys[1];
                        ac->m_RepeatLvKey = ac->m_RepeatLvKeys[1];
                    }
                } else if (ac->m_RepeatLvKey & g_BtlPads[0].m_Trigger[0]) {
                    ac->m_RepeatLvCount++;
                    pressed = true;
                }
            }
        } else {
            if (ac->m_RepeatLvKey & g_BtlPads[0].m_Up[0]) {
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
                if (ac->m_RepeatLvFull == 0) {
                    f32 g;
                    if (pressed) {
                        f32 rate = static_cast<f32>(ac->m_RepeatLvFillBase) * 0.4f;
                        g = ac->m_RepeatLvGauge + step * rate;
                    } else {
                        g = ac->m_RepeatLvGauge;
                    }
                    if (g >= 100.0f) {
                        ac->m_RepeatLvGauge = 100.0f;
                        ac->m_RepeatLvFull = 1;
                        if (ac->m_Flag & ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                            ac->m_RepeatLvFull = -1;
                            ac->m_ResultAC = ACRESULT_PERFECT;
                        }
                    } else {
                        g -= step * ac->m_RepeatLvDecay;
                        ac->m_RepeatLvGauge = g;
                        if (g <= 0.0f) {
                            ac->m_RepeatLvGauge = 0.0f;
                        }
                    }
                } else if (ac->m_RepeatLvFull == -1) {
                    f32 sub = step * (ac->m_RepeatLvDecay * -1.5f);
                    f32 g = ac->m_RepeatLvGauge + sub;
                    ac->m_RepeatLvGauge = g;
                    if (g <= 0.0f) {
                        ac->m_RepeatLvGauge = 0.0f;
                        ac->m_RepeatLvFull = 0;
                    }
                }
                remaining -= step;
            } while (remaining > 0.0f);
        }

        s32 gaugeInt = static_cast<s32>(ac->m_RepeatLvGauge);
        ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE] = gaugeInt;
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
        } else if (ac->m_Flag & ACFLAG_REPEATEDLY_LV_NOBUTTON_LV_1) {
            ac->m_RepeatLvLevel = 1;
        }
        if (ac->m_RepeatLvFull != 0 && !(ac->m_Flag & ACFLAG_REPEATEDLY_LV_NO_100_PLUS)) {
            ac->m_RepeatLvLevel++;
        }
        ac->m_OutputParams[ACOUTPUTPARAM_REPEATEDLY_LV_POWER] = ac->m_RepeatLvLevel;
        if (ac->m_RepeatLvWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_RepeatLvWaitKey)) {
            ac->m_RepeatLvTimeLeft = 0.0f;
        }
        if (ac->m_RepeatLvTimeLeft > 0.0f) {
            ac->m_RepeatLvTimeLeft = std::max(ac->m_RepeatLvTimeLeft - FrameStep(), 0.0f);
            return 1;
        }
        if (ac->m_RepeatLvGauge >= static_cast<f32>(ac->m_Params[6])) {
            ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
            if (ac->m_RepeatLvGauge >= 100.0f) {
                ac->m_ResultAC = ACRESULT_PERFECT;
            } else {
                ac->m_ResultAC = ACRESULT_SUCCESS;
            }
        } else {
            ac->m_Result &= ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS);
            f32 gauge = ac->m_RepeatLvGauge;
            s32 resultAC;
            if (ac->m_Flag & ACFLAG_REPEATEDLY_LV_AC100_PENALTY) {
                // FAKE: keeps the test below apart from the one before.
                FAKE_BARRIER();
                if (gauge <= 0.0f) {
                    resultAC = ACRESULT_MISS;
                } else {
                    resultAC = ACRESULT_FAILED_LATE;
                }
            } else {
                resultAC = ACRESULT_FAILED_LATE;
            }
            ac->m_ResultAC = resultAC;
        }
        RepeatDlyLvStop();
        ac->m_Timer = REPEAT_LV_STEP_STOP;
        return 1;
    }
    case REPEAT_LV_STEP_STOP:
        ac->m_RepeatLvEndWait = 30.0f;
        ac->m_Timer = REPEAT_LV_STEP_CLOSE_WAIT;
        return 1;
    case REPEAT_LV_STEP_CLOSE_WAIT:
        ac->m_RepeatLvEndWait -= FrameStep();
        if (ac->m_RepeatLvEndWait <= 0.0f) {
            ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
            ac->m_Timer = REPEAT_LV_STEP_CLOSED;
        }
        return 1;
    case REPEAT_LV_STEP_CLOSED:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 1;
    default:
        return 1;
    }
}

/** The command's result (ACWork::m_Result). */
s32 RepeatDlyLvResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command; a unit playing it itself closes its display first. */
void RepeatDlyLvStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>()->isReady()) {
            ui::UIRepeatDlyLv* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDlyLv>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_LV_STATE_END;
        }
    }
    ac->m_Timer = REPEAT_LV_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
