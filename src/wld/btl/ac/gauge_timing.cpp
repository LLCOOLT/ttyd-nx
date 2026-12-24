// The stick gauge action command (entry 5 of the action command table).

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_gauge_timing.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIGaugeTiming* Manager::getUI<UIGaugeTiming>() {
    return DynamicCast<UIGaugeTiming>(m_UIs[UI_INDEX_GAUGE_TIMING].get());
}

}  // namespace ui

namespace ac {

namespace {

// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

/** Whether the wave gauge is going down at `deg` of its turn: its second and fourth quarter. */
inline bool IsWaveFalling(f32 deg) {
    return !(deg <= 90.0f) && (deg <= 180.0f || !(deg <= 270.0f));
}

/** Whether the straight gauge is past the middle of its window (half of it on each side of 50). */
inline bool IsGaugePast(const ACWork* ac, f32 gauge) {
    f32 half = static_cast<f32>(ac->m_Params[5]) * 0.5f;
    return gauge - 50.0f >= half;
}

}  // namespace

/** Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise. */
s32 GaugeTimingMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0: {
        s32 kind = ac->m_Params[0];
        ac->m_Timer = 99;
        ac->m_StickTime = 0.0f;
        ac->m_StickPauseTime = 0.0f;
        ac->m_StickLoopCount = 0;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_StickFillTime = 0.0f;
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[1] = 0;
        ac->m_ResultAC = 0;
        ac->m_StickHeld = false;
        ac->m_StickReleasedEarly = false;
        ac->m_StickSound.clear();
        ac->m_StickMaxFrames = ac->m_Params[1];
        for (s32 i = 0; i < AC_STICK_GAUGE_LOG_MAX; i++) {
            // FAKE: the entry's address as an integer keeps the loop from becoming one memset (the original
            // has separate stores with an address each).
            *reinterpret_cast<f32*>(reinterpret_cast<uintptr_t>(ac) + offsetof(ACWork, m_StickGaugeLog) +
                                    i * sizeof(f32)) = 0.0f;
        }
        switch (kind) {
        case 0:
            ac->m_StickKey = BTLPAD_TRIGGERRIGHT;
            ac->m_StickStep = 1;
            ac->m_StickReleased = 1;
            ac->m_OutputParams[0] = 1;
            break;
        case 2:
            ac->m_StickKey = BTLPAD_STICK_LEFT;
            ac->m_StickStep = 0;
            ac->m_StickReleased = 0;
            break;
        default:
            ac->m_StickKey = BTLPAD_A;
            ac->m_StickStep = 1;
            ac->m_StickReleased = 1;
            ac->m_OutputParams[0] = 1;
            break;
        }
        if (ac->m_Params[2] == 1) {
            ac->m_Params[4] &= ~1;
            ac->m_StickGauge = 0.0f;
        } else {
            ac->m_StickGauge = 50.0f;
        }
        g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming>()->start();
        return 1;
    }
    case 100: {
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            s32 roll = dist(math::g_RandomEngine);
            ac->m_Delay = 30.0f;
            ac->m_Timer = 1002;
            ac->m_StickAutoResult = roll < AUTO_SUCCESS_RATE ? 1 : 0;
            return 1;
        }
        ac->m_Timer = ac->m_StickReleased == 0 ? 1000 : 1001;
    }
        // fallthrough
    case 1000:
    case 1001: {
        ac->m_StickTime += FrameStep();
        switch (ac->m_StickStep) {
        case 0:
            if (ac->m_StickReleased == 0 && (ac->m_StickKey & g_BtlPads[0].m_Hold[0])) {
                ac->m_StickStep = 1;
                ac->m_Timer = 1001;
                ac->m_StickTime = 0.0f;
                ac->m_OutputParams[0] = 1;
            }
            break;
        case 1:
            if (ac->m_StickReleased != 0) {
                if ((g_BtlPads[0].m_Hold[0] & ac->m_StickKey) && (g_BtlPads[0].m_Trigger[0] & ac->m_StickKey)) {
                    ac->m_StickStep = 2;
                }
            } else {
                if (!(ac->m_StickKey & g_BtlPads[0].m_Hold[0]) && (ac->m_StickKey & g_BtlPads[0].m_Up[0])) {
                    ac->m_StickStep = 2;
                }
            }
            break;
        }

        // Waiting for the first press: a miss after two seconds.
        if (ac->m_Timer == 1000) {
            if (ac->m_StickTime > 120.0f) {
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_StickGauge = 0.0f;
                ac->m_Timer = 1003;
                ac->m_OutputParams[0] = 2;
            }
            return 1;
        }
        if (static_cast<s32>(ac->m_StickTime) > ac->m_StickMaxFrames) {
            ac->m_Result = AC_RESULT_MISS;
            ac->m_ResultAC = 2;
            ac->m_Timer = 1003;
            return 1;
        }

        f32 prevDeg = ReviseAngle(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4]));
        if (ac->m_StickPauseTime <= 0.0f) {
            ac->m_StickFillTime += FrameStep();
        }

        f32 gauge;
        switch (ac->m_Params[2]) {
        case 1: {
            // A wave: up, down, below and back by quarter turns; a hold above the line pauses it.
            f32 deg = ReviseAngle(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4]));
            if (static_cast<s32>(prevDeg) / 90 != static_cast<s32>(deg) / 90) {
                ac->m_StickFillTime = static_cast<f32>(static_cast<s32>(deg) / 90) * 90.0f;
            }
            if (deg <= 90.0f) {
                gauge = IntplValue(0.0f, 100.0f, 5, static_cast<s32>(deg), 90, false);
            } else if (deg <= 180.0f) {
                gauge = IntplValue(100.0f, 0.0f, 2, static_cast<s32>(deg - 90.0f), 90, false);
            } else if (deg <= 270.0f) {
                gauge = IntplValue(0.0f, 100.0f, 5, static_cast<s32>(deg - 180.0f), 90, false);
            } else {
                gauge = IntplValue(100.0f, 0.0f, 2, static_cast<s32>(deg - 270.0f), 90, false);
            }
            ac->m_StickGauge = gauge;
            if (ac->m_StickPauseTime > 0.0f) {
                ac->m_StickPauseTime -= FrameStep();
                if (ac->m_StickPauseTime <= 0.0f) {
                    if (!ac->m_StickHeld) {
                        goto paused;
                    }
                    ac->m_StickHeld = false;
                    ac->m_StickReleasedEarly = true;
                    goto output;
                }
            } else if ((ac->m_Flag & ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_15COUNT) && static_cast<s32>(gauge) <= 0) {
                ac->m_StickGauge = 0.0f;
                ac->m_StickHeld = false;
                ac->m_StickReleasedEarly = false;
                ac->m_StickPauseTime = 15.0f;
                gauge = 0.0f;
                goto output;
            }
            memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
            ac->m_StickGaugeLog[9] = gauge;
            s32 count = ac->m_Params[6];
            if (count == 0) {
                if (gauge >= static_cast<f32>(ac->m_Params[3])) {
                    if (!ac->m_StickHeld && !ac->m_StickReleasedEarly) {
                        ac->m_StickHeld = true;
                        ac->m_StickPauseTime = static_cast<f32>(ac->m_Params[7]);
                    }
                } else {
                    ac->m_StickHeld = false;
                }
            } else if (count >= 1) {
                for (s32 i = 0; i < count; i++) {
                    if (ac->m_StickGaugeLog[9 - i] >= static_cast<f32>(ac->m_Params[3])) {
                        if (!ac->m_StickHeld && !ac->m_StickReleasedEarly) {
                            ac->m_StickHeld = true;
                            ac->m_StickPauseTime = static_cast<f32>(ac->m_Params[7]);
                        }
                    } else {
                        ac->m_StickHeld = false;
                    }
                }
            }
            goto output;
        }
        case 0: {
            // A straight gauge: still while it pauses, then filling from the middle.
            if (ac->m_StickPauseTime > 0.0f) {
                ac->m_StickPauseTime -= FrameStep();
                if (ac->m_StickPauseTime > 0.0f) {
                    goto paused;
                }
            }
            f32 rate = static_cast<f32>(ac->m_Params[4]) / 100.0f;
            gauge = ac->m_StickFillTime * rate + 50.0f;
            ac->m_StickGauge = gauge;
            if (ac->m_Flag & ACFLAG_GAUGETIMING_POINTCURSOR_LOOP) {
                s32 ig = static_cast<s32>(gauge);
                if (ac->m_Flag & ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_15COUNT) {
                    s32 loops = ig / 100;
                    if (loops > ac->m_StickLoopCount) {
                        ac->m_StickLoopCount = loops;
                        ac->m_StickGauge = 0.0f;
                        ac->m_StickHeld = false;
                        ac->m_StickPauseTime = 15.0f;
                        gauge = 0.0f;
                        goto output;
                    }
                }
                gauge = static_cast<f32>(ig % 100);
                ac->m_StickGauge = gauge;
            }
            memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
            ac->m_StickGaugeLog[9] = gauge;
            s32 count = ac->m_Params[6];
            if (count > 10) {
                count = 10;
            }
            f32 half = static_cast<f32>(ac->m_Params[5]) * 0.5f;
            if (count == 0) {
                if (std::fabs(gauge - 50.0f) <= half) {
                    ac->m_StickHeld = true;
                } else {
                    ac->m_StickHeld = false;
                }
            } else {
                for (s32 i = 0; i < count; i++) {
                    if (std::fabs(ac->m_StickGaugeLog[9 - i] - 50.0f) <= half) {
                        ac->m_StickHeld = true;
                        break;
                    }
                    ac->m_StickHeld = false;
                }
            }
            goto output;
        }
        default:
            gauge = ac->m_StickGauge;
            goto output;
        }

    paused:
        // The pause: the gauge stays empty.
        ac->m_StickGauge = 0.0f;
        memmove(&ac->m_StickGaugeLog[0], &ac->m_StickGaugeLog[1], sizeof(f32) * 9);
        gauge = 0.0f;
        ac->m_StickGaugeLog[9] = 0.0f;
        ac->m_StickHeld = false;
    output:
        ac->m_OutputParams[1] = static_cast<s32>(gauge);
        if (ac->m_StickStep == 2) {
            if (ac->m_StickHeld) {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_ResultCountAC++;
            } else {
                // A miss: 2 when the gauge was going down (second and fourth quarter of the wave, or past
                // the window), 1 when it was going up.
                ac->m_Result = AC_RESULT_MISS;
                if (ac->m_Params[2] != 0
                        ? IsWaveFalling(
                              ReviseAngle(ac->m_StickFillTime * 360.0f / static_cast<f32>(ac->m_Params[4])))
                        : IsGaugePast(ac, gauge)) {
                    ac->m_ResultAC = 2;
                } else {
                    ac->m_ResultAC = 1;
                }
            }
            ac->m_Timer = 1003;
        }
        return 1;
    }
    case 1002:
        ac->m_Delay -= FrameStep();
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_StickAutoResult != 0) {
            ac->m_ResultCountAC++;
            ac->m_Result = AC_RESULT_SUCCESS;
        } else {
            ac->m_Result = AC_RESULT_MISS;
        }
        ac->m_DispFlags |= AC_DISP_FLAG_END;
        return 0;
    case 1003:
    case 1004:
        ac->m_StickEndWait = 30.0f;
        ac->m_DispFlags |= AC_DISP_FLAG_END;
        ac->m_Timer = 1005;
        if (ac->m_StickSound.isValid()) {
            snd::se::Stop(ac->m_StickSound, snd::Fade(0.0f));
        }
        // fallthrough
    case 1005:
        ac->m_StickEndWait -= FrameStep();
        if (ac->m_StickEndWait <= 0.0f) {
            ui::UIGaugeTiming* disp = g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::GAUGE_TIMING_STATE_END;
            ac->m_Timer = 1006;
        }
        return 1;
    case 1006:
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
s32 GaugeTimingResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one unless its display is ending already. */
void GaugeTimingStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & AC_DISP_FLAG_END)) {
        ac->m_Timer = 1004;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
