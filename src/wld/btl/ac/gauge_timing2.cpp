// The second timing gauge action command (unit ui/hud_3, entry 6 of the action command table at
// 0x7100ecefe0): a gauge runs and A is pressed as it passes each mark.

#include <math.h>
#include <random>
#include <stdlib.h>

#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_gauge_timing2.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIGaugeTiming2* Manager::getUI<UIGaugeTiming2>() {
    return DynamicCast<UIGaugeTiming2>(m_UIs[UI_INDEX_GAUGE_TIMING2].get());
}

}  // namespace ui

namespace ac {

namespace {

// The chance in a hundred that the command played by itself succeeds (none).
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

// Where the marks are on the gauge (0 to 100): three of them, or four.
const f32 s_KeyPos3[] = {23.68f, 53.95f, 84.21f};
const f32 s_KeyPos4[] = {17.11f, 39.47f, 61.84f, 84.21f};

}  // namespace

// Runs a frame of the command: m_Params[2] marks on a gauge that runs for m_Params[1] frames;
// a press within m_Params[4] tenths of a mark after it scores it (m_OutputParams[0] counts
// them). 0 once the command has closed or a confused unit's result is drawn, 1 otherwise.
// 0x71004c0030
s32 GaugeTiming2Main() {
    ACWork* ac = g_BattleWork->m_AC;
    f32 wait;
    switch (ac->m_Timer) {
    case 1001:
        // A confused unit's result, after its delay.
        ac->m_Delay -= FrameStep();
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        s32 hits;
        if (ac->m_TimingAutoSuccess != 0) {
            ac->m_Result = AC_RESULT_SUCCESS;
            ac->m_ResultCountAC++;
            s32 count = ac->m_Params[2];
            if (count == 0) {
                hits = 1;
            } else {
                std::uniform_int_distribution<s32> dist(0, abs(count) - 1);
                hits = dist(math::g_RandomEngine) + 1;
            }
        } else {
            ac->m_Result = AC_RESULT_MISS;
            hits = 0;
        }
        ac->m_OutputParams[0] = hits;
        ac->m_DispFlags |= 1;
        return 0;
    case 1002:
    case 1003:
        wait = 30.0f;
        ac->m_OutputParams[1] = 1;
        ac->m_TimingEndWait = 30.0f;
        ac->m_DispFlags |= 1;
        ac->m_Timer = 1004;
        break;
    case 1004:
        wait = ac->m_TimingEndWait;
        break;
    case 1005:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming2>()->start();
        s32 count = ac->m_Params[2];
        ac->m_TimingFrame = 0.0f;
        ac->m_TimingGauge = 0.0f;
        ac->m_TimingTime = 0.0f;
        ac->m_TimingDuration = ac->m_Params[1];
        ac->m_ResultAC = 0;
        ac->m_TimingInWindow = false;
        ac->m_OutputParams[0] = 0;
        ac->m_Timer = 99;
        ac->m_Result = 1;
        ac->m_TimingTotalTime = static_cast<u16>(count * 60);
        const f32* pos = count == 3 ? s_KeyPos3 : s_KeyPos4;
        for (s32 i = 0; i < count; i++) {
            ac->m_TimingKeyResult[i] = 0;
            ac->m_TimingKeyPos[i] = pos[i];
            ac->m_TimingKeyMissed[i] = 0;
        }
        ac->m_OutputParams[1] = 0;
        ac->m_TimingKey = BTLPAD_A;
        return 1;
    }
    case 100:
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            s32 roll = dist(math::g_RandomEngine);
            ac->m_Delay = 30.0f;
            ac->m_Timer = 1001;
            ac->m_TimingAutoSuccess = roll < AUTO_SUCCESS_RATE;
            return 1;
        }
        ac->m_Timer = 1000;
        // fall through
    case 1000: {
        s32 count = ac->m_Params[2];
        ac->m_TimingFrame += FrameStep();
        u32 pressed = g_BtlPads[0].m_Trigger[0] & ac->m_TimingKey;
        bool open = false;
        for (s32 i = 0; i < count; i++) {
            if (ac->m_TimingKeyResult[i] == 0) {
                open = true;
                break;
            }
        }
        if (!open) {
            // Every mark is decided.
            if (ac->m_OutputParams[0] >= 1) {
                ac->m_ResultCountAC++;
                ac->m_Result = AC_RESULT_SUCCESS;
            } else {
                ac->m_Result = AC_RESULT_MISS;
            }
            ac->m_Timer = 1002;
            return 1;
        }
        ac->m_TimingTime += FrameStep();
        f32 gauge = ac->m_TimingTime * 100.0f / static_cast<f32>(ac->m_TimingDuration);
        ac->m_TimingGauge = gauge;
        // The marks the gauge has passed are missed.
        for (s32 i = 0; i < count; i++) {
            if (ac->m_TimingKeyResult[i] == 0 &&
                gauge > ac->m_TimingKeyPos[i] + static_cast<f32>(ac->m_Params[4]) * 0.1f) {
                ac->m_TimingKeyResult[i] = -1;
                if (ac->m_TimingKeyMissed[i] == 0) {
                    ac->m_ResultAC = 2;
                }
            }
        }
        ac->m_TimingInWindow = false;
        for (s32 i = 0; i < count; i++) {
            if (ac->m_TimingKeyResult[i] == 0 && gauge >= ac->m_TimingKeyPos[i] &&
                fabsf(gauge - ac->m_TimingKeyPos[i]) <= static_cast<f32>(ac->m_Params[4]) * 0.1f) {
                ac->m_TimingInWindow = true;
            }
        }
        if (pressed == 0) {
            return 1;
        }
        // The press goes to the first open mark.
        bool done = false;
        for (s32 i = 0; i < count; i++) {
            if (ac->m_TimingKeyResult[i] != 0 || done) {
                continue;
            }
            f32 pos = ac->m_TimingKeyPos[i];
            if (gauge >= pos && fabsf(gauge - pos) <= static_cast<f32>(ac->m_Params[4]) * 0.1f) {
                if (ac->m_TimingKeyMissed[i] == 0) {
                    done = true;
                    ac->m_TimingKeyResult[i] = 1;
                    ac->m_ResultAC = 3;
                    ac->m_OutputParams[0]++;
                } else {
                    ac->m_TimingKeyResult[i] = -1;
                    done = true;
                }
            } else if (gauge < pos &&
                       fabsf(gauge - pos) < fabsf(ac->m_TimingKeyPos[1] - ac->m_TimingKeyPos[0]) &&
                       ac->m_TimingKeyMissed[i] == 0) {
                // Pressed early: the mark is spoiled; the last one is lost.
                ac->m_TimingKeyMissed[i] = 1;
                if (i == count - 1) {
                    ac->m_TimingKeyResult[i] = -1;
                    ac->m_ResultAC = 1;
                    done = true;
                } else {
                    ac->m_ResultAC = 1;
                    done = false;
                }
            } else {
                done = false;
            }
        }
        return 1;
    }
    default:
        return 1;
    }

    // The display stays a while, then closes.
    wait -= FrameStep();
    ac->m_TimingEndWait = wait;
    if (!(wait <= 0.0f)) {
        return 1;
    }
    ui::UIGaugeTiming2* disp = g_BattleWork->m_UIManager->getUI<ui::UIGaugeTiming2>();
    disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
    disp->m_State = ui::GAUGE_TIMING2_STATE_END;
    ac->m_Timer = 1005;
    return 1;
}

// The action command's result (ACWork::m_Result).
s32 GaugeTiming2Result() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one unless bit 0 of
// its display flags is set.
void GaugeTiming2Stop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & 1)) {
        ac->m_Timer = 1003;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
