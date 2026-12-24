// The held power gauge action command (entry 10 of the action command table).

#include <cstring>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_power_gauge.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIPowerGauge* Manager::getUI<UIPowerGauge>() {
    return DynamicCast<UIPowerGauge>(m_UIs[UI_INDEX_POWER_GAUGE].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 POWER_GAUGE_STEP_WAIT_HOLD = 1000;  // waits for the button to be held
const s32 POWER_GAUGE_STEP_RUN = 1001;  // the gauge fills
const s32 POWER_GAUGE_STEP_CONFUSED = 1002;  // a confused unit's result, after a delay
const s32 POWER_GAUGE_STEP_JUDGED = 1003;
const s32 POWER_GAUGE_STEP_STOP = 1004;  // keeps the display up for a while
const s32 POWER_GAUGE_STEP_CLOSE_WAIT = 1005;  // then closes it
const s32 POWER_GAUGE_STEP_CLOSED = 1006;

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [0] ACPOWERGAUGE_INPUTTYPE_*
 * [1] the frames in which the gauge fills, [2] the frames it then stays full
 * [3] the curve it fills by (math::MOVE_TYPE_*)
 * [4] how full it must be for a success
 * [5] its speed in percent
 */
s32 PowerGaugeMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case AC_STEP_INIT:
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>()->start();
        ac->m_Timer = AC_STEP_READY;
        std::memset(&ac->m_PowerTime, 0, offsetof(ACWork, m_PowerMaxFrames) - offsetof(ACWork, m_PowerTime));
        ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 0;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = ACRESULT_NONE;
        ac->m_PowerMaxFrames = ac->m_Params[1] + ac->m_Params[2];
        switch (ac->m_Params[0]) {
        case ACPOWERGAUGE_INPUTTYPE_LR_TRIGGER:
            ac->m_PowerKeys = BTLPAD_TRIGGERLEFT | BTLPAD_TRIGGERRIGHT;
            ac->m_PowerStep = 1;
            ac->m_PowerHoldMode = 1;
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 1;
            break;
        case ACPOWERGAUGE_INPUTTYPE_A_RELEASE:
            // Press and release: nothing is shown as held until the key goes down.
            ac->m_PowerKeys = BTLPAD_A;
            ac->m_PowerStep = 0;
            ac->m_PowerHoldMode = 0;
            break;
        case ACPOWERGAUGE_INPUTTYPE_R_RELEASE:
            ac->m_PowerKeys = BTLPAD_TRIGGERRIGHT;
            ac->m_PowerStep = 0;
            ac->m_PowerHoldMode = 0;
            break;
        case ACPOWERGAUGE_INPUTTYPE_A_TRIGGER:
            // FAKE: keeps this case apart from the default one, which does the same.
            __builtin_assume(ac->m_Params[0] == ACPOWERGAUGE_INPUTTYPE_A_TRIGGER);
            ac->m_PowerKeys = BTLPAD_A;
            ac->m_PowerStep = 1;
            ac->m_PowerHoldMode = 1;
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 1;
            break;
        default:
            ac->m_PowerKeys = BTLPAD_A;
            ac->m_PowerStep = 1;
            ac->m_PowerHoldMode = 1;
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 1;
            break;
        }
        return 1;
    case AC_STEP_START: {
        if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            s32 r = dist(math::g_RandomEngine);
            ac->m_Delay = 30.0f;
            ac->m_Timer = POWER_GAUGE_STEP_CONFUSED;
            ac->m_PowerAutoResult = r < AUTO_SUCCESS_RATE ? 1 : 0;
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 1;
            return 1;
        }
        ac->m_Timer = ac->m_PowerHoldMode == AC_STEP_INIT ? POWER_GAUGE_STEP_WAIT_HOLD : POWER_GAUGE_STEP_RUN;
    }
        // fallthrough
    case POWER_GAUGE_STEP_WAIT_HOLD:
    case POWER_GAUGE_STEP_RUN: {
        ac->m_PowerTime += FrameStep();
        switch (ac->m_PowerStep) {
        case 0:
            // Waiting for a press-and-release command's key to go down.
            if (ac->m_PowerHoldMode != 0) {
                break;
            }
            if (g_BtlPads[0].m_Hold[0] & ac->m_PowerKeys) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerStep = 1;
                ac->m_Timer = POWER_GAUGE_STEP_RUN;
                ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 1;
            }
            break;
        case 1:
            if (ac->m_PowerHoldMode != 0) {
                if ((g_BtlPads[0].m_Hold[0] & ac->m_PowerKeys) && (g_BtlPads[0].m_Trigger[0] & ac->m_PowerKeys)) {
                    ac->m_PowerStep = 2;
                }
            } else {
                if (!(ac->m_PowerKeys & g_BtlPads[0].m_Hold[0]) && (g_BtlPads[0].m_Up[0] & ac->m_PowerKeys)) {
                    ac->m_PowerStep = 2;
                }
            }
            break;
        }
        // FAKE: a true statement about the step that keeps the test below in its place.
        __builtin_assume(ac->m_PowerStep != 999);
        if (!(ac->m_Flag & ACFLAG_ACPOWERGAUGE_GAUGE_GAIN_BUTTONDOWN_ONLY) || ac->m_PowerStep == 1) {
            f32 rate = static_cast<f32>(ac->m_Params[5]) / 100.0f;
            union {
                f32 f;
                u32 u;
            } step{FrameStep()};
            // FAKE: hides the number, which keeps the order of the product.
            step.u = __builtin_annotation(step.u, "fake");
            ac->m_PowerFillTime += rate * step.f;
        }
        if (ac->m_Timer == POWER_GAUGE_STEP_WAIT_HOLD) {
            if (ac->m_PowerTime > 120.0f) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerGauge = 0.0f;
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
                ac->m_Timer = POWER_GAUGE_STEP_JUDGED;
                ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGE_INPUT_START] = 2;
                return 1;
            }
            if (ac->m_PowerTime <= static_cast<f32>(ac->m_Params[1])) {
                ac->m_PowerGauge = IntplValue(0.0f, 100.0f, ac->m_Params[3],
                                              static_cast<s32>(ac->m_PowerFillTime), ac->m_Params[1], false);
                if (ac->m_PowerGauge > 100.0f) {
                    ac->m_PowerGauge = 100.0f;
                }
            }
        } else {
            if (static_cast<s32>(ac->m_PowerTime) > ac->m_PowerMaxFrames) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerGauge = 101.0f;
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
                ac->m_Timer = POWER_GAUGE_STEP_JUDGED;
                return 1;
            }
            if (ac->m_PowerTime <= static_cast<f32>(ac->m_Params[1])) {
                ac->m_PowerGauge = IntplValue(0.0f, 100.0f, ac->m_Params[3],
                                              static_cast<s32>(ac->m_PowerFillTime), ac->m_Params[1], false);
                if (ac->m_PowerGauge > 100.0f) {
                    ac->m_PowerGauge = 100.0f;
                }
            } else {
                ac->m_PowerGauge = 100.0f;
            }
        }
        if (ac->m_PowerStep == 2) {
            if (ac->m_PowerGauge < static_cast<f32>(ac->m_Params[4])) {
                ac->m_Result = ACSTATUS_FAILED;
                switch (ac->m_Params[0]) {
                case ACPOWERGAUGE_INPUTTYPE_LR_TRIGGER:
                    ac->m_ResultAC = ACRESULT_FAILED_LATE;
                    break;
                case ACPOWERGAUGE_INPUTTYPE_A_TRIGGER:
                    // FAKE: keeps this case apart from its neighbours, which do the same.
                    __builtin_assume(ac->m_Params[0] == ACPOWERGAUGE_INPUTTYPE_A_TRIGGER);
                    ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                    break;
                case ACPOWERGAUGE_INPUTTYPE_A_RELEASE:
                    // FAKE: keeps this case apart from its neighbours, which do the same.
                    __builtin_assume(ac->m_Params[0] == ACPOWERGAUGE_INPUTTYPE_A_RELEASE);
                    ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                    break;
                case ACPOWERGAUGE_INPUTTYPE_R_RELEASE:
                    // FAKE: keeps this case apart from its neighbours, which do the same.
                    __builtin_assume(ac->m_Params[0] == ACPOWERGAUGE_INPUTTYPE_R_RELEASE);
                    ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                    break;
                }
            } else {
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_ResultCountAC++;
            }
            ac->m_Timer = POWER_GAUGE_STEP_JUDGED;
        }
        return 1;
    }
    case POWER_GAUGE_STEP_CONFUSED:
        ac->m_Delay -= 1.0f;
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_PowerAutoResult != 0) {
            ac->m_ResultCountAC++;
            ac->m_Result = ACSTATUS_SUCCESS;
        } else {
            ac->m_Result = ACSTATUS_FAILED;
        }
        ac->m_DispFlags |= ACCOMMONFLAG_AC_END_READY;
        ac->m_PowerEndWait = 60.0f;
        ac->m_Timer = POWER_GAUGE_STEP_CLOSE_WAIT;
        return 0;
    case POWER_GAUGE_STEP_JUDGED:
        ac->m_Timer = POWER_GAUGE_STEP_STOP;
        // fallthrough
    case POWER_GAUGE_STEP_STOP:
        ac->m_DispFlags |= ACCOMMONFLAG_AC_END_READY;
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>()->m_State = ui::POWER_GAUGE_STATE_STOPPED;
        ac->m_PowerEndWait = 30.0f;
        ac->m_Timer = POWER_GAUGE_STEP_CLOSE_WAIT;
        // fallthrough
    case POWER_GAUGE_STEP_CLOSE_WAIT:
        ac->m_PowerEndWait -= FrameStep();
        if (!(ac->m_PowerEndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIPowerGauge* disp = g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::POWER_GAUGE_STATE_END;
            ac->m_Timer = POWER_GAUGE_STEP_CLOSED;
        }
        return 1;
    case POWER_GAUGE_STEP_CLOSED:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    default:
        return 1;
    }
}

/** The command's result (ACWork::m_Result). */
s32 PowerGaugeResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one unless its display is ending already. */
void PowerGaugeStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & ACCOMMONFLAG_AC_END_READY)) {
        ac->m_Timer = POWER_GAUGE_STEP_STOP;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
