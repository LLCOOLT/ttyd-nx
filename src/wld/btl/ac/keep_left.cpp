// The held-stick action command (entry 2 of the action command table): hold the stick left while the lights
// fill, and let go on the star.

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_keep_left.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIKeepLeft* Manager::getUI<UIKeepLeft>() {
    return DynamicCast<UIKeepLeft>(m_UIs[UI_INDEX_KEEP_LEFT].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 KEEP_LEFT_STEP_WAIT_HOLD = 1000;  // waits for the stick to be held
const s32 KEEP_LEFT_STEP_HOLD = 1001;  // the lights go on until it is let go
const s32 KEEP_LEFT_STEP_DONE = 1003;
const s32 KEEP_LEFT_STEP_WAIT_STOP = 1004;  // waits for KeepLeftStop
const s32 KEEP_LEFT_STEP_STOP = 1005;  // keeps the display up for a while
const s32 KEEP_LEFT_STEP_CLOSE_WAIT = 1006;  // then closes it
const s32 KEEP_LEFT_STEP_CLOSED = 1007;

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/** Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise. */
s32 KeepLeftMain() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 step = ac->m_Timer;
    bool running;
    ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] = 0;
    if (step != 0) {
        if (ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_TRIGGER] != 0) {
            ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] = 1;
            running = false;
        } else {
            ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] = 0;
            running = true;
        }
    } else {
        ac->m_KeepLeftPrevStep = -1;
        running = true;
    }
    u8 changed = step != ac->m_KeepLeftPrevStep;
    ac->m_KeepLeftPrevStep = step;
    ac->m_KeepLeftStepChanged = changed;
    if (!running) {
        return 1;
    }
    // A step that moves on to another runs that one in the same frame, unless the command is
    // paused (ACWork::m_Params[3]).
    for (;;) {
        for (;;) {
            switch (step) {
            case AC_STEP_INIT: {
                ac->m_KeepLeftLights = 0;
                ac->m_Result = ACSTATUS_WAIT;
                ac->m_ResultAC = ACRESULT_NONE;
                g_BattleWork->m_UIManager->getUI<ui::UIKeepLeft>()->start();
                ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_COUNT_START] = 0;
                ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_COUNT] = 0;
                ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_TRIGGER] = 0;
                ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] = 0;
                ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_OK_TIMING] = 0;
                ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_RESULT] = 0;
                for (s32 i = 0; i < 12; i++) {
                    ac->m_KeepLeftSounds[i] = snd::Handle();
                }
                ac->m_Timer = AC_STEP_READY;
                return 1;
            }
            case AC_STEP_START:
                ac->m_KeepLeftTime = 120.0f;
                ac->m_KeepLeftStarTime = 0.0f;
                ac->m_Timer = KEEP_LEFT_STEP_WAIT_HOLD;
                // fallthrough
            case KEEP_LEFT_STEP_WAIT_HOLD: {
                if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                    if (ac->m_Flags & ACPROPERTY_CONFUSE_ACT_WAIT) {
                        ac->m_Delay -= FrameStep();
                        if (ac->m_Delay >= 0.0f) {
                            return 1;
                        }
                    }
                    s32 roll;
                    {
                        std::uniform_int_distribution<s32> dist(0, 99);
                        roll = dist(math::g_RandomEngine);
                    }
                    if (roll < AUTO_SUCCESS_RATE) {
                        ac->m_Result = ACSTATUS_SUCCESS;
                        ac->m_ResultCountAC++;
                        return 0;
                    } else {
                        ac->m_Result = ACSTATUS_FAILED;
                    }
                    return 0;
                }
                if (!(g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) && ac->m_AutoSuccessCount <= 0) {
                    ac->m_KeepLeftTime -= FrameStep();
                    if (!(ac->m_KeepLeftTime <= 0.0f)) {
                        return 1;
                    }
                } else {
                    ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_COUNT_START] = 1;
                    ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_COUNT] = 0;
                    ac->m_Timer = KEEP_LEFT_STEP_HOLD;
                    ac->m_KeepLeftLights = 1;
                    return 1;
                }
                // The stick was never held.
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
                ac->m_Timer = KEEP_LEFT_STEP_DONE;
                changed = true;
                ac->m_KeepLeftStepChanged = true;
                ac->m_KeepLeftPrevStep = KEEP_LEFT_STEP_DONE;
                step = KEEP_LEFT_STEP_DONE;
                if (ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] != 0) {
                    return 1;
                }
                continue;
            }
            case KEEP_LEFT_STEP_HOLD: {
                s32 autoCount = ac->m_AutoSuccessCount;
                if (autoCount > 0) {
                    ac->m_AutoSuccessCount = autoCount - 1;
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_Timer = KEEP_LEFT_STEP_DONE;
                    ac->m_ResultAC = ACRESULT_SUCCESS;
                }
                if (changed) {
                    ac->m_KeepLeftTime = 0.0f;
                } else {
                    ac->m_KeepLeftTime -= FrameStep();
                    ac->m_KeepLeftStarTime += FrameStep();
                }
                if (ac->m_KeepLeftTime < 0.0f) {
                    // The next light.
                    s32 lit = ac->m_KeepLeftLights;
                    ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_COUNT]++;
                    ac->m_KeepLeftLights = lit + 1;
                    s32 star = ac->m_Params[ACPARAM_STICKKEEPLEFT_COUNT_MAX];
                    if (lit > star) {
                        // Held past the star.
                        ac->m_Timer = KEEP_LEFT_STEP_DONE;
                        ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_RESULT] = 2;
                        ac->m_ResultAC = ACRESULT_FAILED_LATE;
                        ac->m_Result &= ~ACSTATUS_WAIT;
                        if (ac->m_Flag & ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS) {
                            ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
                        }
                        goto next;
                    } else {
                        bool playing = ac->m_KeepLeftSounds[lit - 1].isValid();
                        if (lit >= star && !playing) {
                            ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_OK_TIMING] = 1;
                        }
                        ac->m_KeepLeftStarTime = 0.0f;
                        f32 wait = static_cast<f32>(ac->m_Params[ACPARAM_STICKKEEPLEFT_COUNT_INTERVAL]);
                        ac->m_KeepLeftTime = wait;
                        if (ac->m_KeepLeftLights > ac->m_Params[ACPARAM_STICKKEEPLEFT_COUNT_MAX]) {
                            f32 extra = static_cast<f32>(ac->m_Params[ACPARAM_STICKKEEPLEFT_SUCCESS_FRAME]) - wait;
                            if (extra > 0.0f) {
                                ac->m_KeepLeftTime = extra + wait;
                            }
                            if (autoCount > 0) {
                                break;
                            }
                            return 1;
                        }
                    }
                } else if (!(g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT)) {
                    // Let go: on the star, or too early.
                    s32 result;
                    if (ac->m_KeepLeftLights == ac->m_Params[ACPARAM_STICKKEEPLEFT_COUNT_MAX] + 1) {
                        if (!(ac->m_Flag & ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS) &&
                            static_cast<f32>(ac->m_Params[ACPARAM_STICKKEEPLEFT_SUCCESS_FRAME]) -
                                    ac->m_KeepLeftStarTime <
                                0.0f) {
                            // Let go after the star's window closed.
                            result = ACRESULT_FAILED_LATE;
                            goto lost;
                        }
                        ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_RESULT] = 3;
                        ac->m_ResultAC = ACRESULT_SUCCESS;
                        ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
                        ac->m_Timer = KEEP_LEFT_STEP_DONE;
                        goto next;
                    } else if (!(ac->m_Flag & ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS)) {
                        // Let go before the star.
                        result = ACRESULT_FAILED_EARLY;
                    lost:
                        ac->m_OutputParams[ACOUTPUTPARAM_STICKKEEPLEFT_RESULT] = result;
                        ac->m_ResultAC = result;
                        ac->m_Result &= ~ACSTATUS_WAIT;
                        ac->m_Timer = KEEP_LEFT_STEP_DONE;
                        goto next;
                    }
                }
                if (autoCount > 0) {
                next:
                    // The steps store the next one; run it below.
                    break;
                }
                return 1;
            }
            case KEEP_LEFT_STEP_DONE:
                ac->m_Timer = KEEP_LEFT_STEP_WAIT_STOP;
                return 1;
            case KEEP_LEFT_STEP_STOP:
                ac->m_KeepLeftEndWait = 30.0f;
                ac->m_Timer = KEEP_LEFT_STEP_CLOSE_WAIT;
                return 1;
            case KEEP_LEFT_STEP_CLOSE_WAIT: {
                ac->m_KeepLeftEndWait -= FrameStep();
                if (!(ac->m_KeepLeftEndWait <= 0.0f)) {
                    return 1;
                }
                ui::UIKeepLeft* disp = g_BattleWork->m_UIManager->getUI<ui::UIKeepLeft>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::KEEP_LEFT_STATE_END;
                ac->m_Timer = KEEP_LEFT_STEP_CLOSED;
                return 1;
            }
            case KEEP_LEFT_STEP_CLOSED:
                ac->m_MainFunc = nullptr;
                ac->m_ResultFunc = nullptr;
                ac->m_DispFunc = nullptr;
                ac->m_StopFunc = nullptr;
                return 1;
            default:
                // The steps that wait: for the start and for KeepLeftStop.
                return 1;
            }
            break;
        }
        step = ac->m_Timer;
        changed = step != ac->m_KeepLeftPrevStep;
        ac->m_KeepLeftPrevStep = step;
        ac->m_KeepLeftStepChanged = changed;
        if (ac->m_Params[ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE] != 0) {
            return 1;
        }
    }
}

/** The command's result (ACWork::m_Result). */
s32 KeepLeftResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command; a unit playing it itself closes its display first. */
void KeepLeftStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIKeepLeft>()->isReady()) {
            ui::UIKeepLeft* disp = g_BattleWork->m_UIManager->getUI<ui::UIKeepLeft>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::KEEP_LEFT_STATE_END;
        }
    }
    ac->m_Timer = KEEP_LEFT_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
