// The air gauge action command (entry 8 of the action command table).

#include <cmath>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_air_gauge.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIAirGauge* Manager::getUI<UIAirGauge>() {
    return DynamicCast<UIAirGauge>(m_UIs[UI_INDEX_AIR_GAUGE].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Step from AC_STEP_START on. Names invented.
const s32 AIR_GAUGE_STEP_RUN = 1000;  // presses fill the gauge
const s32 AIR_GAUGE_STEP_CONFUSED = 1001;  // a confused unit's result, after a delay
const s32 AIR_GAUGE_STEP_STOP = 1002;  // keeps the display up for a while
const s32 AIR_GAUGE_STEP_CLOSE_WAIT = 1003;  // then closes it
const s32 AIR_GAUGE_STEP_CLOSED = 1004;

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

/** How fast the gauge rises when A has been held for `frame` frames. */
struct AirGaugeRiseEntry {
    s32 frame;
    f32 rate;
    bool holdOk;  // not held for too long
};

/** The gauge's rise by the frames A has been held, most from 20 to 40 of them; ended by -1. */
AirGaugeRiseEntry s_AirGaugeRiseTable[] = {
    {0, 0.0f, true},
    {20, 1.0f, true},
    {40, 1.0f, true},
    {80, 0.0f, false},
    {-1, -1.0f, false},
};

inline f32 FrameStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

}  // namespace

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [1] the frames the command lasts
 * [2] the number of levels, [3] to [6] where on the gauge each level after the first starts
 * [7] the gauge's fall a frame, in hundredths
 * [8], [9] its rise a frame while A has been held for 20 and for 40 frames, in hundredths
 */
s32 AirGaugeMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Step) {
    case AC_STEP_INIT:
        g_BattleWork->m_UIManager->getUI<ui::UIAirGauge>()->start();
        ac->m_AirTime = 0.0f;
        ac->m_Step = AC_STEP_READY;
        ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 0;
        ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_ADJUST] = 0;
        ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = 0;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = ACRESULT_NONE;
        // FAKE: m_AirGauge to m_AirHoldOk, cleared by their distance from m_AirTime.
        __builtin_memset(reinterpret_cast<u8*>(&ac->m_AirTime) + 4, 0, 13);

        return 1;
    case AC_STEP_START:
        if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                s32 level = Irand(ac->m_Params[2] - 1);
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = level + 1;
                s32 delay;
                switch (level) {
                case 0:
                    delay = ac->m_Params[3] - 1;
                    break;
                case 1:
                    delay = ac->m_Params[4] - 1;
                    break;
                case 2:
                    delay = ac->m_Params[5] - 1;
                    break;
                default:
                    // FAKE: hides the number, so that this case stays apart from the one above.
                    delay = __builtin_annotation(ac->m_Params[5] + 1, "keep");
                    break;
                }
                // FAKE: hides the number, so that both arms of the test keep their own conversion.
                ac->m_Delay = __builtin_bit_cast(
                    f32, __builtin_annotation(__builtin_bit_cast(u32, static_cast<f32>(delay)), "ifd"));
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = 100;
            } else {
                f32 delay = static_cast<f32>(ac->m_Params[3] / 2);
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 0;
                ac->m_Delay = delay;
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = 0;
            }
            // FAKE: hides the number, which keeps this store the last one.
            ac->m_Step = __builtin_annotation(AIR_GAUGE_STEP_CONFUSED, "sched");
            return 1;
        }
        ac->m_Step = AIR_GAUGE_STEP_RUN;
        // fallthrough
    case AIR_GAUGE_STEP_RUN: {
        f32 remaining = FrameStep();
        u8 canPress = 1;
        while (remaining > 0.0f) {
            f32 step = std::fmin(remaining, 1.0f);
            // FAKE: hides the step, so that m_AirTime is read first.
            f32 stepAnn = __builtin_bit_cast(
                f32, __builtin_annotation(__builtin_bit_cast(u32, step), "step"));
            ac->m_AirTime += stepAnn;
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_A) {
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_ADJUST] = 1;
                // FAKE: BTLPAD_A, read as a byte.
                u8 trig = reinterpret_cast<const u8*>(&g_BtlPads[0].m_Trigger[0])[1] & 1;
                // FAKE: hides canPress, so that the button is read first.
                u8 cp = static_cast<u8>(__builtin_annotation(static_cast<u32>(canPress), "cp"));
                if (trig & cp) {
                    canPress = 0;
                    ac->m_AirPressCount++;
                    ac->m_AirHoldTime = 0.0f + step;
                } else {
                    ac->m_AirHoldTime += step;
                }
            } else {
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_ADJUST] = 0;
                ac->m_AirHoldTime = 0.0f;
            }
            ACWork* cur = g_BattleWork->m_AC;
            f32 gain = static_cast<f32>(cur->m_Params[7]) / 100.0f;
            s_AirGaugeRiseTable[1].rate = static_cast<f32>(cur->m_Params[8]) / 100.0f;
            s_AirGaugeRiseTable[2].rate = static_cast<f32>(cur->m_Params[9]) / 100.0f;
            s32 holdFrame = static_cast<s32>(cur->m_AirHoldTime);
            AirGaugeRiseEntry* entry = s_AirGaugeRiseTable;
            while (entry->frame < holdFrame) {
                entry++;
                if (entry->frame < 0) {
                    cur->m_AirHoldOk = false;
                    goto apply_gain;
                }
            }
            if (entry->frame <= 0) {
                if (entry->frame >= 0) {
                    cur->m_AirHoldOk = true;
                } else {
                    cur->m_AirHoldOk = false;
                }
            } else {
                cur->m_AirHoldOk = entry->holdOk;
                gain -= IntplValue(entry[-1].rate, entry->rate, 0,
                                   static_cast<s32>(cur->m_AirHoldTime -
                                                    static_cast<f32>(entry[-1].frame)),
                                   entry->frame - entry[-1].frame, false);
            }
        apply_gain:
            ac->m_AirGauge -= step * gain;
            if (ac->m_AirGauge < 0.0f) {
                ac->m_AirGauge = 0.0f;
            } else if (ac->m_AirGauge > 100.0f) {
                ac->m_AirGauge = 100.0f;
            }
            remaining -= step;
        }
        if (static_cast<s32>(ac->m_AirTime) >= ac->m_Params[1]) {
            if (ac->m_AirPressCount == 0) {
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 0;
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = 0;
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_MISS;
                ac->m_Step = AIR_GAUGE_STEP_STOP;
                return 1;
            }
            ac->m_ResultCountAC++;
            f32 gauge = ac->m_AirGauge;
            if (gauge <= 0.0f) {
                // FAKE: hides the pointer: the original stores two of these fields twice.
                ACWork* acMiss = reinterpret_cast<ACWork*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>(ac), "miss"));
                acMiss->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 0;
                acMiss->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = 0;
                acMiss->m_ResultAC = ACRESULT_MISS;
                acMiss->m_Result = ACSTATUS_FAILED;
                acMiss->m_Step = AIR_GAUGE_STEP_STOP;
                goto set_gauge_rate;
            }
            ac->m_Result = ACSTATUS_SUCCESS;
            ac->m_ResultAC = ACRESULT_SUCCESS;
            // The level reached: 1 below m_Params[3], then one more for each start in m_Params[3] to [6] that the
            // gauge is not below, up to the m_Params[2] levels there are.
            // FAKE: the gotos and the pointer hidden for the last level of each case keep the stores of the levels
            // apart, which the compiler would merge.
            if (gauge < static_cast<f32>(ac->m_Params[3])) {
                ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 1;
                goto set_gauge_rate;
            }
            {
                s32 levelNum = ac->m_Params[2];
                if (levelNum > 2) {
                    goto check_level_3;
                }
                // FAKE: hides the pointer (see above).
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r2"))
                    ->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 2;
                goto set_gauge_rate;
            check_level_3:
                if (gauge < static_cast<f32>(ac->m_Params[4])) {
                    ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 2;
                    goto set_gauge_rate;
                }
                if (levelNum > 3) {
                    goto check_level_4;
                }
                // FAKE: hides the pointer (see above).
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r3"))
                    ->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 3;
                goto set_gauge_rate;
            check_level_4:
                if (gauge < static_cast<f32>(ac->m_Params[5])) {
                    ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 3;
                    goto set_gauge_rate;
                }
                if (levelNum > 4) {
                    goto check_level_5;
                }
                // FAKE: hides the pointer (see above).
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r4"))
                    ->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 4;
                goto set_gauge_rate;
            check_level_5:
                if (gauge < static_cast<f32>(ac->m_Params[6])) {
                    ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 4;
                    goto set_gauge_rate;
                }
                // FAKE: hides the pointer (see above).
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r5"))
                    ->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] = 5;
            }
        set_gauge_rate:
            ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE] = static_cast<s32>(gauge);
            ac->m_Step = AIR_GAUGE_STEP_STOP;
        }
        return 1;
    }
    case AIR_GAUGE_STEP_CONFUSED:
        ac->m_Delay -= FrameStep();
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_OutputParams[ACOUTPUTPARAM_AIRGAUGE_LV] < 1) {
            ac->m_Result = ACSTATUS_FAILED;
            ac->m_ResultAC = ACRESULT_MISS;
        } else {
            ac->m_Result = ACSTATUS_SUCCESS;
            ac->m_ResultAC = ACRESULT_SUCCESS;
            ac->m_ResultCountAC++;
        }
        ac->m_Step = AIR_GAUGE_STEP_STOP;
        return 1;
    case AIR_GAUGE_STEP_STOP:
        ac->m_AirEndWait = 30.0f;
        ac->m_Step = AIR_GAUGE_STEP_CLOSE_WAIT;
        // fallthrough
    case AIR_GAUGE_STEP_CLOSE_WAIT:
        ac->m_AirEndWait -= FrameStep();
        if (!(ac->m_AirEndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIAirGauge* disp = g_BattleWork->m_UIManager->getUI<ui::UIAirGauge>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::AIR_GAUGE_STATE_END;
            ac->m_Step = AIR_GAUGE_STEP_CLOSED;
        }
        return 1;
    case AIR_GAUGE_STEP_CLOSED:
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
s32 AirGaugeResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one. */
void AirGaugeStop() {
    g_BattleWork->m_AC->m_Step = AIR_GAUGE_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
