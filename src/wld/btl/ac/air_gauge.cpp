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

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

/** How fast the gauge falls once the button has rested for `frame` frames. */
struct AirGaugeDecayEntry {
    s32 frame;
    f32 rate;
    bool mashing;
};

/** The gauge's fall by the frames since the last press; ended by -1. */
AirGaugeDecayEntry s_AirGaugeDecayTable[] = {
    {0, 0.0f, true},
    {20, 1.0f, true},
    {40, 1.0f, true},
    {80, 0.0f, false},
    {-1, -1.0f, false},
};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

/** Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise. */
s32 AirGaugeMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0:
        g_BattleWork->m_UIManager->getUI<ui::UIAirGauge>()->start();
        ac->m_AirTime = 0.0f;
        ac->m_Timer = 99;
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[1] = 0;
        ac->m_OutputParams[2] = 0;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = 0;
        // FAKE: m_AirGauge to m_AirMashing, cleared by their distance from m_AirTime.
        __builtin_memset(reinterpret_cast<u8*>(&ac->m_AirTime) + 4, 0, 13);

        return 1;
    case 100:
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                s32 level = Irand(ac->m_Params[2] - 1);
                ac->m_OutputParams[0] = level + 1;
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
                    // FAKE: keep default switch arm distinct from case 2 in SimplifyCFG.
                    delay = __builtin_annotation(ac->m_Params[5] + 1, "keep");
                    break;
                }
                // FAKE: keep sitofp inside the if/else arms before SimplifyCFG sinks it.
                ac->m_Delay = __builtin_bit_cast(
                    f32, __builtin_annotation(__builtin_bit_cast(u32, static_cast<f32>(delay)), "ifd"));
                ac->m_OutputParams[2] = 100;
            } else {
                f32 delay = static_cast<f32>(ac->m_Params[3] / 2);
                ac->m_OutputParams[0] = 0;
                ac->m_Delay = delay;
                ac->m_OutputParams[2] = 0;
            }
            // FAKE: preserve store order before `mov w0, #1` in MachineScheduler without INLINEASM.
            ac->m_Timer = __builtin_annotation(1001, "sched");
            return 1;
        }
        ac->m_Timer = 1000;
        // fallthrough
    case 1000: {
        f32 remaining = FrameStep();
        u8 canPress = 1;
        while (remaining > 0.0f) {
            f32 step = std::fmin(remaining, 1.0f);
            // FAKE: keep m_AirTime load before step in ReassociatePass without INLINEASM.
            f32 stepAnn = __builtin_bit_cast(
                f32, __builtin_annotation(__builtin_bit_cast(u32, step), "step"));
            ac->m_AirTime += stepAnn;
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_A) {
                ac->m_OutputParams[1] = 1;
                // FAKE: BTLPAD_A, read as a byte.
                u8 trig = reinterpret_cast<const u8*>(&g_BtlPads[0].m_Trigger[0])[1] & 1;
                // FAKE: keep trig load before canPress in ReassociatePass without INLINEASM.
                u8 cp = static_cast<u8>(__builtin_annotation(static_cast<u32>(canPress), "cp"));
                if (trig & cp) {
                    canPress = 0;
                    ac->m_AirPressCount++;
                    ac->m_AirIdleTime = 0.0f + step;
                } else {
                    ac->m_AirIdleTime += step;
                }
            } else {
                ac->m_OutputParams[1] = 0;
                ac->m_AirIdleTime = 0.0f;
            }
            ACWork* cur = g_BattleWork->m_AC;
            f32 gain = static_cast<f32>(cur->m_Params[7]) / 100.0f;
            s_AirGaugeDecayTable[1].rate = static_cast<f32>(cur->m_Params[8]) / 100.0f;
            s_AirGaugeDecayTable[2].rate = static_cast<f32>(cur->m_Params[9]) / 100.0f;
            s32 idleFrame = static_cast<s32>(cur->m_AirIdleTime);
            AirGaugeDecayEntry* entry = s_AirGaugeDecayTable;
            while (entry->frame < idleFrame) {
                entry++;
                if (entry->frame < 0) {
                    cur->m_AirMashing = false;
                    goto apply_gain;
                }
            }
            if (entry->frame <= 0) {
                if (entry->frame >= 0) {
                    cur->m_AirMashing = true;
                } else {
                    cur->m_AirMashing = false;
                }
            } else {
                cur->m_AirMashing = entry->mashing;
                gain -= IntplValue(entry[-1].rate, entry->rate, 0,
                                   static_cast<s32>(cur->m_AirIdleTime -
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
                ac->m_OutputParams[0] = 0;
                ac->m_OutputParams[2] = 0;
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 4;
                ac->m_Timer = 1002;
                return 1;
            }
            ac->m_ResultCountAC++;
            f32 gauge = ac->m_AirGauge;
            if (gauge <= 0.0f) {
                // FAKE: preserve redundant op2/timer stores before set_op2 across DSEPass.
                ACWork* acMiss = reinterpret_cast<ACWork*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>(ac), "miss"));
                acMiss->m_OutputParams[0] = 0;
                acMiss->m_OutputParams[2] = 0;
                acMiss->m_ResultAC = 4;
                acMiss->m_Result = AC_RESULT_MISS;
                acMiss->m_Timer = 1002;
                goto set_op2;
            }
            ac->m_Result = AC_RESULT_SUCCESS;
            ac->m_ResultAC = 3;
            if (gauge < static_cast<f32>(ac->m_Params[3])) {
                ac->m_OutputParams[0] = 1;
                goto set_op2;
            }
            {
                s32 p2 = ac->m_Params[2];
                if (p2 > 2) {
                    goto chk4;
                }
                // FAKE: keep FalseBB unmerged as NextBB so SelectionDAG keeps `cmp #2/#3/#4; b.le`
                // and avoids `select` on rank 4/5 before BranchFolding tail-merges.
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r2"))
                    ->m_OutputParams[0] = 2;
                goto set_op2;
            chk4:
                if (gauge < static_cast<f32>(ac->m_Params[4])) {
                    ac->m_OutputParams[0] = 2;
                    goto set_op2;
                }
                if (p2 > 3) {
                    goto chk5;
                }
                // FAKE: the annotation hides `ac` from the optimiser.
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r3"))
                    ->m_OutputParams[0] = 3;
                goto set_op2;
            chk5:
                if (gauge < static_cast<f32>(ac->m_Params[5])) {
                    ac->m_OutputParams[0] = 3;
                    goto set_op2;
                }
                if (p2 > 4) {
                    goto chk6;
                }
                // FAKE: the annotation hides `ac` from the optimiser.
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r4"))
                    ->m_OutputParams[0] = 4;
                goto set_op2;
            chk6:
                if (gauge < static_cast<f32>(ac->m_Params[6])) {
                    ac->m_OutputParams[0] = 4;
                    goto set_op2;
                }
                // FAKE: the annotation hides `ac` from the optimiser.
                reinterpret_cast<ACWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(ac), "r5"))
                    ->m_OutputParams[0] = 5;
            }
        set_op2:
            ac->m_OutputParams[2] = static_cast<s32>(gauge);
            ac->m_Timer = 1002;
        }
        return 1;
    }
    case 1001:
        ac->m_Delay -= FrameStep();
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_OutputParams[0] < 1) {
            ac->m_Result = AC_RESULT_MISS;
            ac->m_ResultAC = 4;
        } else {
            ac->m_Result = AC_RESULT_SUCCESS;
            ac->m_ResultAC = 3;
            ac->m_ResultCountAC++;
        }
        ac->m_Timer = 1002;
        return 1;
    case 1002:
        ac->m_AirEndWait = 30.0f;
        ac->m_Timer = 1003;
        // fallthrough
    case 1003:
        ac->m_AirEndWait -= FrameStep();
        if (!(ac->m_AirEndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIAirGauge* disp = g_BattleWork->m_UIManager->getUI<ui::UIAirGauge>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::AIR_GAUGE_STATE_END;
            ac->m_Timer = 1004;
        }
        return 1;
    case 1004:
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
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
