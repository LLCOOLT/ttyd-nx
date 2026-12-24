// The wide timing action command (entry 1 of the action command table).

#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_timing_wide.h"
#include "wld/system.h"
#include "pouch/pouch.h"
#include "math/random.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UITimingWide* Manager::getUI<UITimingWide>() {
    return DynamicCast<UITimingWide>(m_UIs[UI_INDEX_TIMING_WIDE].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 TIMING_WIDE_STEP_WAIT_KEY = 1000;  // waits for the stick to be held
const s32 TIMING_WIDE_STEP_RUN = 1001;  // judges the press
const s32 TIMING_WIDE_STEP_CONFUSED = 1002;  // a confused unit's press
const s32 TIMING_WIDE_STEP_WAIT_STOP = 1003;  // waits for TimingWideStop
const s32 TIMING_WIDE_STEP_STOP = 1004;  // closes the display
const s32 TIMING_WIDE_STEP_CLOSE_WAIT = 1005;  // and waits for it
const s32 TIMING_WIDE_STEP_CLOSED = 1006;

}  // namespace

/**
 * The command's main: m_Params[1] is its last frame, m_Params[2] and m_Params[3] the window the key is to be
 * pressed in. 0 once it is finished.
 */
s32 TimingWideMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case AC_STEP_INIT: {
        g_BattleWork->m_UIManager->getUI<ui::UITimingWide>()->start();
        ac->m_TimingWideTime = 0.0f;
        ac->m_ResultAC = ACRESULT_NONE;
        s32 kind = ac->m_Params[0];
        if (static_cast<u32>(kind) < 6) {
            // The key of each kind and how it is to be pressed (m_TimingWideKeyMode: -1 let go now, 1 pressed
            // now, 0 not held).
            switch (kind) {
            case ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE:
                ac->m_TimingWideKey = BTLPAD_STICK_LEFT;
                ac->m_TimingWideKeyMode = 0;
                break;
            case ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE:
                ac->m_TimingWideKey = BTLPAD_STICK_RIGHT;
                ac->m_TimingWideKeyMode = 0;
                break;
            case ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_TRIGGER:
                ac->m_TimingWideKey = BTLPAD_STICK_LEFT;
                ac->m_TimingWideKeyMode = -1;
                break;
            case ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE_TRIGGER:
                ac->m_TimingWideKey = BTLPAD_STICK_RIGHT;
                ac->m_TimingWideKeyMode = -1;
                break;
            case ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_INPUT_WAIT:
                ac->m_TimingWideKey = BTLPAD_STICK_LEFT;
                ac->m_TimingWideKeyMode = 0;
                break;
            case ACTIMINGWIDE_INPUTTYPE_A:
                ac->m_TimingWideKey = BTLPAD_A;
                ac->m_TimingWideKeyMode = 1;
                break;
            }
        } else {
            ac->m_TimingWideKey = BTLPAD_STICK_LEFT;
            ac->m_TimingWideKeyMode = 0;
        }
        ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RESULT] = 0;
        ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RELEASE_BUTTON_INPUT] = 0;
        ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING] = 0;
        ac->m_Timer = AC_STEP_READY;
        ac->m_Result = ACSTATUS_WAIT;
        return 1;
    }
    case AC_STEP_START:
        if (!(ac->m_Flags & ACPROPERTY_CONFUSE_ACT) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            ac->m_TimingWideDisp = 1;
            ac->m_Timer = ac->m_Params[0] == ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_INPUT_WAIT
                              ? TIMING_WIDE_STEP_WAIT_KEY
                              : TIMING_WIDE_STEP_RUN;
            return 1;
        } else {
            // A confused unit presses at random.
            // BUG: the roll is never below 0, so this never succeeds.
            if (math::Randi(99) < 0) {
                ac->m_Delay = Irand(ac->m_Params[3] - ac->m_Params[2]) + ac->m_Params[2];
            } else {
                ac->m_Delay = 0.0f;
                if (ac->m_Params[2] > 0) {
                    ac->m_Delay = Irand(ac->m_Params[2]);
                }
                if (ac->m_Delay <= 0.0f) {
                    ac->m_Delay = ac->m_Params[1] + 2;
                }
            }
            ac->m_Timer = TIMING_WIDE_STEP_CONFUSED;
            ac->m_TimingWideDisp = 2;
            return 1;
        }
        break;
    case TIMING_WIDE_STEP_WAIT_KEY:
        // Kind 4 waits for the key first.
        if (ac->m_TimingWideKey & g_BtlPads[0].m_Trigger[0]) {
            ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RELEASE_BUTTON_INPUT] = 1;
            ac->m_Timer = TIMING_WIDE_STEP_RUN;
        }
        return 1;
    case TIMING_WIDE_STEP_RUN: {
        f32 time = pouch::g_PouchData->fieldTimeStep + ac->m_TimingWideTime;
        ac->m_TimingWideTime = time;
        s32 frame = static_cast<s32>(time);
        if (frame > ac->m_Params[1]) {
            ac->m_Result = ACSTATUS_FAILED;
            ac->m_ResultAC = ACRESULT_FAILED_LATE;
            ac->m_Timer = TIMING_WIDE_STEP_STOP;
            ac->m_TimingWideDisp = 4;
            if (!(ac->m_Flag & ACFLAG_TIMINGWIDE_NO_FADE_OUT)) {
                return 1;
            }
            ac->m_Timer = TIMING_WIDE_STEP_WAIT_STOP;
            ac->m_TimingWideDisp = 3;
            return 1;
        } else {
            bool pressed;
            if (ac->m_TimingWideKeyMode == 1) {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Trigger[0]) != 0;
            } else if (ac->m_TimingWideKeyMode == -1) {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Up[0]) != 0;
            } else {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Hold[0]) == 0;
            }
            if (frame < ac->m_Params[2] || frame >= ac->m_Params[3]) {
                ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING] = 0;
                // FAKE: hides the value from the compiler, which gives the original's form of the test.
                FAKE_VALUE(pressed);
                if (!pressed) {
                    return 1;
                }
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RESULT] = -1;
                s32 early = frame;
                // FAKE: hides the number from the compiler, so that it does not join this test with the one
                // above.
                FAKE_VALUE(early);
                if (ac->m_Params[2] > early) {
                    ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                } else {
                    ac->m_ResultAC = ACRESULT_FAILED_LATE;
                }
            } else {
                ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING] = 1;
                if (!pressed) {
                    return 1;
                }
                ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RESULT] = 1;
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultCountAC++;
                ac->m_ResultAC = ACRESULT_SUCCESS;
            }
        }
        ac->m_Timer = TIMING_WIDE_STEP_STOP;
        ac->m_TimingWideDisp = 4;
        if (!(ac->m_Flag & ACFLAG_TIMINGWIDE_NO_FADE_OUT)) {
            return 1;
        }
        ac->m_Timer = TIMING_WIDE_STEP_WAIT_STOP;
        ac->m_TimingWideDisp = 3;
        return 1;
    }
    case TIMING_WIDE_STEP_CONFUSED: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 cur = ac->m_TimingWideTime;
        f32 wait = ac->m_Delay;
        f32 time = step + cur;
        ac->m_TimingWideTime = time;
        f32 delay = wait - pouch::g_PouchData->fieldTimeStep;
        s32 frame = static_cast<s32>(time);
        ac->m_Delay = delay;
        if (frame > ac->m_Params[1]) {
            ac->m_Result = ACSTATUS_FAILED;
            return 0;
        }
        if (!(delay < 0.0f)) {
            return 1;
        }
        if (frame >= ac->m_Params[2] && frame < ac->m_Params[3]) {
            ac->m_Result = ACSTATUS_SUCCESS;
            ac->m_ResultCountAC++;
            ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RESULT] = 1;
            return 0;
        }
        ac->m_Result = ACSTATUS_FAILED;
        ac->m_OutputParams[ACOUTPUTPARAM_TIMINGWIDE_RESULT] = -1;
        return 0;
    }
    case TIMING_WIDE_STEP_WAIT_STOP:
        return 1;
    case TIMING_WIDE_STEP_STOP: {
        ac->m_TimingWideEndWait = 60.0f;
        ac->m_Timer = TIMING_WIDE_STEP_CLOSE_WAIT;
        ui::UITimingWide* display = g_BattleWork->m_UIManager->getUI<ui::UITimingWide>();
        if (g_BattleWork->m_AC->m_Params[4] < 0) {
            display->m_CloseSpeed = 12.0f;
        }
        display->m_State = ui::TIMING_WIDE_STATE_END;
        ac->m_TimingWideDisp = 5;
    }
    // fall through
    case TIMING_WIDE_STEP_CLOSE_WAIT:
        ac->m_TimingWideEndWait -= pouch::g_PouchData->fieldTimeStep;
        if (!(ac->m_TimingWideEndWait <= 0.0f)) {
            return 1;
        }
        ac->m_Timer = TIMING_WIDE_STEP_CLOSED;
        ac->m_TimingWideDisp = 6;
        return 1;
    case TIMING_WIDE_STEP_CLOSED:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    default:
        return 1;
    }
}


/** The action command's result (ACWork::m_Result). */
s32 TimingWideResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the action command: moves its step (ACWork::m_Timer) to the stopping one. */
void TimingWideStop() {
    g_BattleWork->m_AC->m_Timer = TIMING_WIDE_STEP_STOP;
}

/** The field clock's step this frame. */
f32 GetFrameStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
