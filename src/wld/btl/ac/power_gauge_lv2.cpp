// The second power gauge action command (entry 11 of the action command table).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_power_gauge_lv2.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIPowerGaugeLv2* Manager::getUI<UIPowerGaugeLv2>() {
    return DynamicCast<UIPowerGaugeLv2>(m_UIs[UI_INDEX_POWER_GAUGE_LV2].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 POWER_LV2_STEP_RUN = 1000;  // holding A fills the gauge
const s32 POWER_LV2_STEP_CONFUSED = 1001;  // a confused unit's result, after a delay
const s32 POWER_LV2_STEP_JUDGED = 1002;
const s32 POWER_LV2_STEP_STOP = 1003;  // keeps the display up for a while
const s32 POWER_LV2_STEP_CLOSE_WAIT = 1004;  // then closes it
const s32 POWER_LV2_STEP_CLOSED = 1005;

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [1] the gauge's rise a frame and [2] its fall, in hundredths
 * [3] the number of levels, [4] the lowest one that is a success
 * [5] how much of [1] counts while A is held, [6] how much of it is lost when A is held in a pause, in percent
 */
s32 PowerGaugeLv2Main() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case AC_STEP_INIT: {
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGaugeLv2>()->start();
        ac->m_Timer = AC_STEP_READY;
        ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] = 0;
        ac->m_ResultAC = ACRESULT_NONE;
        ac->m_Result = ACSTATUS_WAIT;
        // FAKE: the members from m_PowerLv2Time to m_PowerLv2Active are set in one go, as if they were a
        // struct.
        struct Init {
            f32 time;
            s32 maxFrames;
            f32 gauge;
            u32 key;
            f32 fillRate;
            f32 decayRate;
            bool hasMax;
            bool held;
            bool active;
        };
        *reinterpret_cast<Init*>(&ac->m_PowerLv2Time) =
            Init{0.0f, 420, 0.0f, BTLPAD_A, 0.0f, 0.0f, false, false, false};
        ac->m_PowerLv2FillRate = static_cast<f32>(ac->m_Params[1]) * 0.01f;
        ac->m_PowerLv2DecayRate = static_cast<f32>(ac->m_Params[2]) * 0.01f;
        ac->m_PowerLv2PauseStart[0] =
            static_cast<s16>(std::uniform_int_distribution<s32>(0, 14)(math::g_RandomEngine) + 60);
        ac->m_PowerLv2PauseStart[1] =
            static_cast<s16>(std::uniform_int_distribution<s32>(0, 14)(math::g_RandomEngine) + 180);
        ac->m_PowerLv2PauseStart[2] =
            static_cast<s16>(std::uniform_int_distribution<s32>(0, 14)(math::g_RandomEngine) + 300);
        return 1;
    }
    case AC_STEP_START: {
        if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            s32 out = 0;
            if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                out = Irand(ac->m_Params[3] - 1) + 1;
            }
            ac->m_Delay = 30.0f;
            ac->m_Timer = POWER_LV2_STEP_CONFUSED;
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] = out;
            return 1;
        }
        ac->m_Timer = POWER_LV2_STEP_RUN;
    }
        // fallthrough
    case POWER_LV2_STEP_RUN: {
        ac->m_PowerLv2Time += FrameStep();
        s32 frame = static_cast<s32>(ac->m_PowerLv2Time);
        if (ac->m_PowerLv2MaxFrames < frame) {
            if (ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] < ac->m_Params[4]) {
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
            } else {
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                if (ac->m_PowerLv2Gauge >= 100.0f) {
                    ac->m_ResultAC = ACRESULT_PERFECT;
                }
                ac->m_ResultCountAC++;
            }
            ac->m_Timer = POWER_LV2_STEP_JUDGED;
            return 1;
        }
        u32 held = ac->m_PowerLv2Key & g_BtlPads[0].m_Hold[0];
        ac->m_PowerLv2Held = true;
        bool paused = false;
        for (s32 i = 0; i < 3; i++) {
            s32 start = ac->m_PowerLv2PauseStart[i];
            if (start <= frame && frame < start + 45) {
                paused = true;
                ac->m_PowerLv2Held = false;
                break;
            }
        }
        ac->m_PowerLv2Active = held != 0;
        if (!ac->m_PowerLv2HasMax) {
            // Holding fills the gauge (a pause window drains it instead); it decays every frame
            // it is below full.
            if (held != 0) {
                if (!paused) {
                    ac->m_PowerLv2Gauge +=
                        ac->m_PowerLv2FillRate * static_cast<f32>(ac->m_Params[5]) * 0.01f * FrameStep();
                } else {
                    ac->m_PowerLv2Gauge +=
                        ac->m_PowerLv2FillRate * static_cast<f32>(ac->m_Params[6]) * -0.01f * FrameStep();
                }
            }
            if (ac->m_PowerLv2Gauge >= 100.0f) {
                ac->m_PowerLv2Gauge = 100.0f;
                ac->m_PowerLv2HasMax = true;
            } else {
                ac->m_PowerLv2Gauge -= ac->m_PowerLv2DecayRate * FrameStep();
                if (ac->m_PowerLv2Gauge <= 0.0f) {
                    ac->m_PowerLv2Gauge = 0.0f;
                }
            }
        }
        s32 maxOut = ac->m_Params[3];
        s32 val = static_cast<s32>(ac->m_PowerLv2Gauge * static_cast<f32>(maxOut) / 100.0f);
        if (val >= maxOut) {
            val = maxOut - 1;
        }
        ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] = val;
        // Bit 0 of the flags (no name known) leaves the last level out.
        if (!(ac->m_Flag & 1) && ac->m_PowerLv2Gauge >= 100.0f) {
            ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] = val + 1;
        }
        return 1;
    }
    case POWER_LV2_STEP_CONFUSED:
        ac->m_Delay -= 1.0f;
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_OutputParams[ACOUTPUTPARAM_POWERGAUGELV2_LV] < ac->m_Params[4]) {
            ac->m_Result = ACSTATUS_FAILED;
            return 0;
        }
        ac->m_Result = ACSTATUS_SUCCESS;
        ac->m_ResultCountAC++;
        return 0;
    case POWER_LV2_STEP_JUDGED:
    case POWER_LV2_STEP_STOP:
        ac->m_PowerLv2EndWait = 30.0f;
        ac->m_DispFlags |= ACCOMMONFLAG_AC_END_READY;
        ac->m_Timer = POWER_LV2_STEP_CLOSE_WAIT;
        // fallthrough
    case POWER_LV2_STEP_CLOSE_WAIT:
        ac->m_PowerLv2EndWait -= FrameStep();
        if (!(ac->m_PowerLv2EndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIPowerGaugeLv2* disp = g_BattleWork->m_UIManager->getUI<ui::UIPowerGaugeLv2>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::POWER_GAUGE_LV2_STATE_END;
            ac->m_Timer = POWER_LV2_STEP_CLOSED;
        }
        return 1;
    case POWER_LV2_STEP_CLOSED:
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
s32 PowerGaugeLv2Result() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one unless its display is ending already. */
void PowerGaugeLv2Stop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & ACCOMMONFLAG_AC_END_READY)) {
        ac->m_Timer = POWER_LV2_STEP_STOP;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
