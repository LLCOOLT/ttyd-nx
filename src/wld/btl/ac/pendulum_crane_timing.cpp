// The pendulum (the shell shield's swing) action command (entry 7 of the action command table).

#include <cmath>
#include <random>

#include "math/math.h"
#include "math/random.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_pendulum_crane_timing.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIPendulumCraneTiming* Manager::getUI<UIPendulumCraneTiming>() {
    return DynamicCast<UIPendulumCraneTiming>(m_UIs[UI_INDEX_PENDULUM_CRANE_TIMING].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Step from AC_STEP_START on. Names invented.
const s32 PENDULUM_STEP_SWING = 1000;  // swings until A is pressed
const s32 PENDULUM_STEP_STOP = 1002;  // keeps the display up for a while
const s32 PENDULUM_STEP_CLOSE_WAIT = 1003;  // then closes it
const s32 PENDULUM_STEP_CLOSED = 1004;

/** A stretch of the swing, up to `threshold` (in ten thousandths), and the strength it gives. */
struct PendulumThreshold {
    u16 threshold;
    u16 level;
};

/** The strength over a whole swing: greatest in the middle. */
const PendulumThreshold s_PendulumThresholds[7] = {
    {2018, 2},
    {3509, 4},
    {4509, 6},
    {5491, 8},
    {6491, 6},
    {7982, 4},
    {10000, 2},
};

/** `angle` in 0 to 360. */
inline f32 WrapDeg(f32 angle) {
    f32 r = std::fmod(angle, 360.0f);
    if (std::isnan(r)) {
        r = 0.0f;
    }
    if (r < 0.0f) {
        r += 360.0f;
        if (r >= 360.0f) {
            r = 0.0f;
        }
    }
    return r;
}

/** The half of the swing in which the pendulum goes back. */
inline bool IsSwingingBack(f32 phase) {
    return phase >= 90.0f && phase < 270.0f;
}

/** The components of the unit's rotation centre offset other than POSITION_KEEP. */
inline void SetRotateOffset(unit::BTLUNIT* unit, f32 x, f32 y, f32 z) {
    unit::SetPositionKeep(unit->m_RotateOffset, x, y, z);
}

/**
 * Turns the pendulum's angle (degrees, any turn) into its place on the gauge: 0 at 45 degrees to
 * one side, 50 hanging straight down, 100 at 45 degrees to the other.
 */
inline f32 GetPendulumPct(f32 angle) {
    if (std::fabs(angle) >= 180.0f) {
        if (angle < 0.0f) {
            angle += 360.0f;
        } else {
            angle -= 360.0f;
        }
    }
    f32 pct = (angle + 45.0f) * 100.0f / 90.0f;
    if (pct < 0.0f) {
        pct = 0.0f;
    }
    if (pct > 100.0f) {
        pct = 100.0f;
    }
    return pct;
}

}  // namespace

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [1], [2] the unit that swings and its part
 * [3] how high above the unit the point is that it swings around
 * [4] the length of half a swing
 * [5] the frames the command lasts
 */
s32 PendulumCraneTimingMain() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* unit = g_BattleWork->getUnit(ac->m_Params[1]);
    (void)unit->getParts(ac->m_Params[2]);
    switch (ac->m_Step) {
    case AC_STEP_INIT:
        g_BattleWork->m_UIManager->getUI<ui::UIPendulumCraneTiming>()->start();
        ac->m_PendulumPhaseOffset = 0;
        ac->m_OutputParams[ACOUTPUTPARAM_PENDULUMCRANETIMING_TIMING_DECIDE] = 0;
        ac->m_PendulumElapsed = ac->m_Params[4];
        ac->m_PendulumSpeed = 3.0f;
        ac->m_PendulumAngle = 0.0f;
        ac->m_PendulumSide = -1;
        ac->m_PendulumKey = BTLPAD_A;
        ac->m_PendulumTime = 0.0f;
        (void)g_BattleWork->m_UIManager->getUI<ui::UIPendulumCraneTiming>();
        ac->m_OutputParams[ACOUTPUTPARAM_PENDULUMCRANETIMING_HP] = 8;
        (void)g_BattleWork->m_UIManager->getUI<ui::UIPendulumCraneTiming>();
        ac->m_OutputParams[ACOUTPUTPARAM_PENDULUMCRANETIMING_MIN_HP] = 2;
        ac->m_PendulumFrame = 50.0f;
        ac->m_Step = AC_STEP_READY;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = ACRESULT_NONE;
        // FAKE: Invalidate instead of clear, for the original's order of the two stores.
        ac->m_PendulumSound.Invalidate();
        return 1;
    case AC_STEP_START: {
        SetRotateOffset(unit, 0.0f, static_cast<f32>(ac->m_Params[3]), 0.0f);
        unit = g_BattleWork->getUnit(ac->m_Params[1]);
        (void)unit->getParts(ac->m_Params[2]);
        ac->m_PendulumOrigin.set_x(unit->m_Position.get_x());
        ac->m_PendulumOrigin.set_y(unit->m_Position.get_y());
        ac->m_PendulumOrigin.set_z(unit->m_Position.get_z());
        ac->m_PendulumTime = 0.0f;
        ac->m_PendulumScale = 0.5f;
        ac->m_PendulumSwing = 1;
        // FAKE: clears a W that is 0 already, as the original does.
        ac->m_PendulumTarget._v = nn::util::neon::VectorZeroW(ac->m_PendulumOrigin._v);
        unit->getBodyParts()->playSe("SE_BTL_NOKT_ShellShield_Swing", 0.0f, 1.0f, 0.0f);
        ac->m_Step = PENDULUM_STEP_SWING;
    }
        // fallthrough
    case PENDULUM_STEP_SWING: {
        f32 prevFrame = ac->m_PendulumFrame;
        ac->m_PendulumTime += GetFrameStep();

        ac->m_PendulumPhase = static_cast<f32>((ac->m_PendulumElapsed + ac->m_PendulumPhaseOffset) %
                                               (ac->m_Params[4] * 2)) *
                              360.0f / static_cast<f32>(ac->m_Params[4] * 2);
        f32 prevAngle = WrapDeg(math::SinDeg(ac->m_PendulumPhase) * 45.0f);
        ac->m_PendulumAngle = prevAngle;
        f32 dir = IsSwingingBack(ac->m_PendulumPhase) ? -1.0f : 1.0f;

        // With bit 0 of the flags (no name known) the triggers hold the swing back: R on the way back, L on
        // the way out.
        s32 delta = 0;
        bool hold = false;
        u32 trigger = 0;
        if (ac->m_Flag & 1) {
            u32 trigR = g_BtlPads[0].m_Data[0].triggerRight;
            if (trigR >= 11) {
                bool back = IsSwingingBack(ac->m_PendulumPhase);
                if (static_cast<u32>(g_BtlPads[0].m_Data[0].triggerLeft) <= 9 && back) {
                    hold = true;
                    trigger = trigR;
                }
            } else if (trigR != 10) {
                u32 trigL = g_BtlPads[0].m_Data[0].triggerLeft;
                if (dir > 0.0f && trigL >= 11) {
                    hold = true;
                    trigger = trigL;
                }
            }
        }
        if (hold) {
            f32 pull = static_cast<f32>(trigger) * (1.0f / 128.0f);
            if (pull > 1.0f) {
                pull = 1.0f;
            }
            // FAKE: the test is always false; it only keeps the order of the two factors.
            f32 speed = ac->m_PendulumSpeed;
            delta = static_cast<s32>(pull * (GetFrameStep() * (__builtin_constant_p(speed) ? 0.0f : speed) * -0.95f));
        }
        ac->m_PendulumPhaseOffset += delta;

        ac->m_PendulumElapsed += static_cast<s32>(ac->m_PendulumSpeed * GetFrameStep());
        ac->m_PendulumPhase = static_cast<f32>((ac->m_PendulumElapsed + ac->m_PendulumPhaseOffset) %
                                               (ac->m_Params[4] * 2)) *
                              360.0f / static_cast<f32>(ac->m_Params[4] * 2);
        f32 angle = WrapDeg(math::SinDeg(ac->m_PendulumPhase) * 45.0f);
        ac->m_PendulumAngle = angle;

        unit->m_Rotate.set_x(0.0f);
        unit->m_Rotate.set_y(0.0f);
        f32 rotZ = WrapDeg(angle);
        if (rotZ >= 360.0f) {
            rotZ = 0.0f;
        }
        unit->m_Rotate.set_z(rotZ);

        f32 dir2 = IsSwingingBack(ac->m_PendulumPhase) ? -1.0f : 1.0f;
        angle = ac->m_PendulumAngle;
        if (prevAngle <= 0.0f && angle > 0.0f) {
            unit->getBodyParts()->playSe("SE_BTL_NOKT_ShellShield_Swing", 0.0f, 1.0f, 0.0f);
        } else if (prevAngle >= 0.0f && angle < 0.0f) {
            unit->getBodyParts()->playSe("SE_BTL_NOKT_ShellShield_Swing", 0.0f, 1.0f, 0.0f);
        }
        if (dir != dir2) {
            ac->m_PendulumSwing = 0;
        }

        f32 pct = GetPendulumPct(ac->m_PendulumAngle);
        (void)g_BattleWork->m_UIManager->getUI<ui::UIPendulumCraneTiming>();
        u16 val;
// Kept (possibly original): the loop is not unrolled in the original.
#pragma clang loop unroll(disable)
        for (const PendulumThreshold* p = s_PendulumThresholds;; p++) {
            if (static_cast<f32>(p->threshold) / 100.0f < pct) {
                continue;
            }
            val = p->level;
            break;
        }
        ac->m_OutputParams[ACOUTPUTPARAM_PENDULUMCRANETIMING_HP] = val;
        ac->m_PendulumFrame = pct;

        s32 pctInt = static_cast<s32>(GetPendulumPct(ac->m_PendulumAngle));
        s32 side = -1;
        if (pctInt < 6) {
            side = 0;
        } else if (pctInt >= 95) {
            side = 1;
        }
        if (side >= 0 && side != ac->m_PendulumSide) {
            ac->m_PendulumSide = side;
        }

        if (ac->m_PendulumKey & g_BtlPads[0].m_Trigger[0]) {
            ac->m_OutputParams[ACOUTPUTPARAM_PENDULUMCRANETIMING_TIMING_DECIDE] = 1;
            if (val >= 4) {
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = val > 7 ? ACRESULT_PERFECT : ACRESULT_SUCCESS;
            } else {
                ac->m_Result = ACSTATUS_FAILED;
                // Swinging toward the middle is too early, away from it too late.
                ac->m_ResultAC = pct < 50.0f
                                     ? (prevFrame < pct ? ACRESULT_FAILED_EARLY : ACRESULT_FAILED_LATE)
                                     : (prevFrame < pct ? ACRESULT_FAILED_LATE : ACRESULT_FAILED_EARLY);
            }
            ac->m_ResultCountAC++;
            ac->m_Step = PENDULUM_STEP_STOP;
        } else if (static_cast<s32>(ac->m_PendulumTime) > ac->m_Params[5]) {
            ac->m_Result = ACSTATUS_FAILED;
            ac->m_ResultAC = ACRESULT_FAILED_LATE;
            ac->m_Step = PENDULUM_STEP_STOP;
        }
        return 1;
    }
    case PENDULUM_STEP_STOP:
        ac->m_DispFlags |= ACCOMMONFLAG_AC_END_READY;
        ac->m_PendulumEndWait = 30.0f;
        if (ac->m_PendulumSound.isValid()) {
            snd::se::Stop(ac->m_PendulumSound, snd::Fade(0.0f));
            ac->m_PendulumSound.clear();
        }
        ac->m_Step = PENDULUM_STEP_CLOSE_WAIT;
        // fallthrough
    case PENDULUM_STEP_CLOSE_WAIT:
        ac->m_PendulumEndWait -= GetFrameStep();
        if (ac->m_PendulumEndWait <= 0.0f) {
            ui::UIPendulumCraneTiming* disp = g_BattleWork->m_UIManager->getUI<ui::UIPendulumCraneTiming>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::PENDULUM_CRANE_TIMING_STATE_END;
            ac->m_Step = PENDULUM_STEP_CLOSED;
        }
        return 1;
    case PENDULUM_STEP_CLOSED:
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
s32 PendulumCraneTimingResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one unless its display is ending already. */
void PendulumCraneTimingStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & ACCOMMONFLAG_AC_END_READY)) {
        ac->m_Step = PENDULUM_STEP_STOP;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
