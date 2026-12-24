// The signal timing action command (entry 12 of the action command table).

#include <random>

#include "fake.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_signal_timing.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UISignalTiming* Manager::getUI<UISignalTiming>() {
    return DynamicCast<UISignalTiming>(m_UIs[UI_INDEX_SIGNAL_TIMING].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 SIGNAL_STEP_NEXT = 1000;  // the next signal
const s32 SIGNAL_STEP_RUN = 1001;  // judges the presses
const s32 SIGNAL_STEP_DONE = 1002;
const s32 SIGNAL_STEP_WAIT_STOP = 1003;  // waits for SignalTimingStop
const s32 SIGNAL_STEP_STOP = 1004;  // keeps the display up for a while
const s32 SIGNAL_STEP_CLOSE_WAIT = 1005;  // then closes it
const s32 SIGNAL_STEP_CLOSED = 1006;

// Any button, trigger or direction of the stick; the same without the triggers.
const u32 ANY_KEY = 0xfff00;
const u32 ANY_KEY_BUT_TRIGGERS = 0xf0f00;

/** The buttons and the stick's directions the signals can show. */
const u32 s_SignalButtons[4] = {BTLPAD_A, BTLPAD_B, BTLPAD_X, BTLPAD_Y};
const u32 s_SignalStickDirs[4] = {BTLPAD_STICK_UP, BTLPAD_STICK_DOWN, BTLPAD_STICK_LEFT, BTLPAD_STICK_RIGHT};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/**
 * Runs a frame of the command; a step that finishes the command runs the next step in the same frame. Always
 * returns 1.
 *
 * The parameters (ACWork::m_Params):
 * [0] the number of signals to press at, [6] the signals shown before them
 * [2] the frames from one signal to the next
 * [3] the hits needed for a success
 * [4] ACSIGNALTIMING_BUTTON_*
 * [7], [8] together the frames in which a press counts
 */
s32 SignalTimingMain() {
    ACWork* ac = g_BattleWork->m_AC;
    bool loop;
    do {
        loop = false;
        switch (ac->m_Timer) {
        case AC_STEP_INIT: {
            ac->m_ResultAC = ACRESULT_NONE;
            ac->m_Result = ACSTATUS_WAIT;
            g_BattleWork->m_UIManager->getUI<ui::UISignalTiming>()->start();
            ac->m_SignalHits = 0;
            ac->m_SignalMisses = 0;
            ac->m_SignalStep = 0;
            ac->m_SignalIndex = 0;
            ac->m_SignalTime = 0.0f;
            s32 difficulty = g_BattleWork->m_AC->m_Difficulty;
            ac->m_SignalResults[0] = 0;
            ac->m_SignalResults[1] = 0;
            ac->m_SignalInWindow = false;
            ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT] = 0;
            ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE] = 0;
            s32 count = ac->m_Params[0];
            ac->m_SignalResults[2] = 0;
            ac->m_SignalResults[3] = 0;
            ac->m_SignalResults[4] = 0;
            s32 mode = ac->m_Params[4];
            ac->m_SignalDifficulty = difficulty;
            switch (mode) {
            case ACSIGNALTIMING_BUTTON_4DIR:
            case ACSIGNALTIMING_BUTTON_RANDOM_ABXY:
                for (s32 i = 0; i < ac->m_Params[0]; i++) {
                    u32 key;
                    bool unique;
                    do {
                        s32 dirMode = ac->m_Params[4];
                        std::uniform_int_distribution<s32> dist(0, 3);
                        s32 idx = dist(math::g_RandomEngine);
                        key = dirMode == ACSIGNALTIMING_BUTTON_4DIR ? s_SignalStickDirs[idx] : s_SignalButtons[idx];
                        unique = true;
                        for (s32 j = i - 1; j >= 0; j--) {
                            if (ac->m_SignalKeys[j] == key) {
                                unique = false;
                            }
                        }
                    } while (!unique);
                    ac->m_SignalKeys[i] = key;
                }
                break;
            default:
                if (count > 0) {
                    for (s32 i = 0; i < count; i++) {
                        ac->m_SignalKeys[i] = BTLPAD_A;
                    }
                }
                break;
            }
            ac->m_SignalCurrentKey = ac->m_SignalKeys[0];
            ac->m_Timer = AC_STEP_READY;
            break;
        }
        case AC_STEP_START: {
            if (ac->m_AutoSuccessCount <= 0) {
                s32 step = ac->m_SignalStep;
                s32 interval = ac->m_Params[2];
                ac->m_SignalEarlyStart = step * interval;
                ac->m_SignalWindowStart = step * interval;
                ac->m_SignalLateEnd = (step + 1) * interval - 1;
                ACWork* cur = g_BattleWork->m_AC;
                ac->m_SignalWindowEnd = step * interval + cur->m_Params[8] + cur->m_Params[7] - 1;
            } else {
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_AutoSuccessCount--;
                ac->m_Timer = SIGNAL_STEP_DONE;
                loop = true;
                break;
            }
            // fall through
        }
        case SIGNAL_STEP_NEXT: {
            s32 interval = ac->m_Params[2];
            ac->m_SignalJudged = 0;
            ac->m_Timer = SIGNAL_STEP_RUN;
            ac->m_SignalIndex++;
            ac->m_SignalNextFrame = ac->m_SignalIndex * interval - 1;
            // fall through
        }
        case SIGNAL_STEP_RUN: {
            ac->m_SignalTime += FrameStep();
            if (ac->m_SignalJudged == 0 && ac->m_SignalStep >= ac->m_Params[6] &&
                static_cast<s32>(ac->m_SignalTime) >= ac->m_SignalWindowStart &&
                static_cast<s32>(ac->m_SignalTime) <= ac->m_SignalWindowEnd) {
                ac->m_SignalInWindow = true;
            } else {
                ac->m_SignalInWindow = false;
            }

            u32 trig = g_BtlPads[0].m_Trigger[0];
            bool match = false;
            bool anyPressed = false;
            if (ac->m_Params[4] == ACSIGNALTIMING_BUTTON_RANDOM_ABXY) {
                if (trig & ANY_KEY) {
                    anyPressed = true;
                    match = trig == ac->m_SignalCurrentKey;
                }
            } else if (trig & ANY_KEY_BUT_TRIGGERS) {
                if (ac->m_Params[4] != ACSIGNALTIMING_BUTTON_A) {
                    if (ac->m_Params[4] != ACSIGNALTIMING_BUTTON_4DIR || !(trig & (BTLPAD_A | BTLPAD_B | BTLPAD_X | BTLPAD_Y))) {
                        anyPressed = true;
                        u32 key = ac->m_SignalCurrentKey;
                        // FAKE: keeps the order of the two operands below.
                        FAKE_VALUE(trig);
                        match = (trig & key) != 0;
                    }
                } else {
                    u32 key = ac->m_SignalCurrentKey;
                    // FAKE: keeps the order of the two operands below.
                    FAKE_VALUE(trig);
                    anyPressed = (trig & key) != 0;
                    match = anyPressed;
                }
            }

            s32 hits = ac->m_SignalHits;
            s32 misses = ac->m_SignalMisses;
            s32 count = ac->m_Params[0];
            if (ac->m_SignalStep >= ac->m_Params[6]) {
                bool canJudge = hits + misses < count && anyPressed;
                s32 judged = ac->m_SignalJudged;
                if (canJudge == true && judged == 0) {
                    s32 frame = static_cast<s32>(ac->m_SignalTime);
                    ac->m_SignalJudged = 1;
                    if (ac->m_SignalWindowStart <= frame && frame <= ac->m_SignalWindowEnd && match) {
                        ac->m_SignalHits = hits + 1;
                        ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT] = ac->m_SignalHits;
                        ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE] = 1;
                        if (ac->m_SignalStep < count + ac->m_Params[6]) {
                            ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = 1;
                            ac->m_ResultAC = ACRESULT_SUCCESS;
                            if (ac->m_SignalIndex >= ac->m_Params[0] + ac->m_Params[6]) {
                                ac->m_Timer = SIGNAL_STEP_DONE;
                                ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT] = ac->m_SignalHits;
                                ac->m_Result = ac->m_SignalHits >= ac->m_Params[3] ? ACSTATUS_SUCCESS
                                                                                           : ACSTATUS_FAILED;
                                ac->m_ResultAC = ac->m_SignalHits >= ac->m_Params[3] ? ACRESULT_SUCCESS
                                                                                           : ACRESULT_FAILED_LATE;
                                loop = true;
                                break;
                            }
                        }
                        if (ac->m_Flag & ACFLAG_SIGNALTIMING_SUCCESS_QUICK_END) {
                            ac->m_Timer = SIGNAL_STEP_DONE;
                            ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT] = ac->m_SignalHits;
                            ac->m_Result = ac->m_SignalHits >= ac->m_Params[3] ? ACSTATUS_SUCCESS
                                                                                       : ACSTATUS_FAILED;
                            ac->m_ResultAC = ac->m_SignalHits >= ac->m_Params[3] ? ACRESULT_SUCCESS
                                                                                       : ACRESULT_FAILED_LATE;
                            loop = true;
                        }
                    } else if (ac->m_SignalStep < count + ac->m_Params[6]) {
                        if (ac->m_SignalEarlyStart <= frame) {
                            ac->m_SignalMisses = misses + 1;
                            ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = -1;
                            ac->m_ResultAC = !match ? ACRESULT_MISS
                                                    : (static_cast<s32>(ac->m_SignalTime) < ac->m_SignalWindowEnd
                                                           ? ACRESULT_FAILED_EARLY
                                                           : ACRESULT_FAILED_LATE);
                            ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE] = -1;
                        } else {
                            ac->m_SignalJudged = 0;
                        }
                    }
                }
            }
            if (ac->m_SignalJudged == 0 && static_cast<s32>(ac->m_SignalTime) > ac->m_SignalWindowEnd) {
                ac->m_SignalJudged = 1;
                ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE] = -1;
                if (ac->m_SignalStep >= ac->m_Params[6] && ac->m_SignalStep < ac->m_Params[0] + ac->m_Params[6]) {
                    ac->m_SignalMisses++;
                    ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = -1;
                    ac->m_ResultAC = ACRESULT_FAILED_LATE;
                }
            }
            if (ac->m_SignalJudged != 0) {
                s32 total = ac->m_Params[0] + ac->m_Params[6];
                if (ac->m_SignalStep < total && ++ac->m_SignalStep < total) {
                    s32 step = ac->m_SignalStep;
                    s32 interval = ac->m_Params[2];
                    ac->m_SignalWindowStart = step * interval;
                    s32 early = step * interval - 10;
                    ac->m_SignalLateEnd = (step + 1) * interval - 1;
                    BattleWork* btl = g_BattleWork;
                    ac->m_SignalEarlyStart = early;
                    ACWork* cur = btl->m_AC;
                    ac->m_SignalWindowEnd = step * interval + cur->m_Params[8] + cur->m_Params[7] - 1;
                    ac->m_SignalJudged = 0;
                    if (step >= ac->m_Params[6]) {
                        ac->m_SignalCurrentKey = ac->m_SignalKeys[step - ac->m_Params[6]];
                    }
                }
            }
            s32 time = static_cast<s32>(ac->m_SignalTime);
            if (ac->m_SignalIndex * ac->m_Params[2] <= time) {
                if (ac->m_SignalIndex < ac->m_Params[0] + ac->m_Params[6]) {
                    ac->m_Timer = SIGNAL_STEP_NEXT;
                } else {
                    ac->m_Timer = SIGNAL_STEP_DONE;
                    ac->m_OutputParams[ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT] = ac->m_SignalHits;
                    ac->m_Result = ac->m_SignalHits >= ac->m_Params[3] ? ACSTATUS_SUCCESS
                                                                               : ACSTATUS_FAILED;
                    loop = true;
                }
            }
            break;
        }
        case SIGNAL_STEP_DONE:
            ac->m_Timer = SIGNAL_STEP_WAIT_STOP;
            break;
        case SIGNAL_STEP_WAIT_STOP:
            // Waits for SignalTimingStop (SIGNAL_STEP_STOP).
            break;
        case SIGNAL_STEP_STOP:
            ac->m_DispFlags |= ACCOMMONFLAG_AC_END_READY;
            ac->m_SignalInWindow = false;
            ac->m_SignalEndWait = 30.0f;
            ac->m_Timer = SIGNAL_STEP_CLOSE_WAIT;
            break;
        case SIGNAL_STEP_CLOSE_WAIT:
            ac->m_SignalEndWait -= FrameStep();
            if (!(ac->m_SignalEndWait <= 0.0f)) {
                break;
            }
            {
                ui::UISignalTiming* disp = g_BattleWork->m_UIManager->getUI<ui::UISignalTiming>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::SIGNAL_TIMING_STATE_END;
                ac->m_Timer = SIGNAL_STEP_CLOSED;
            }
            break;
        case SIGNAL_STEP_CLOSED:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_DispFunc = nullptr;
            ac->m_StopFunc = nullptr;
            break;
        default:
            break;
        }
    } while (loop);
    return 1;
}

/** The command's result (ACWork::m_Result). */
s32 SignalTimingResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one. */
void SignalTimingStop() {
    g_BattleWork->m_AC->m_Timer = SIGNAL_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
