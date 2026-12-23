// The second power gauge action command (unit ui/hud, entry 11 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_power_gauge_lv2.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

// 0x71004749f0
template <>
UIPowerGaugeLv2* Manager::getUI<UIPowerGaugeLv2>() {
    return DynamicCast<UIPowerGaugeLv2>(m_UIs[UI_INDEX_POWER_GAUGE_LV2].get());
}

}  // namespace ui

namespace ac {

namespace {

// The chance in a hundred that a command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100474550
s32 PowerGaugeLv2Main() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGaugeLv2>()->start();
        ac->m_Timer = 99;
        ac->m_OutputParams[0] = 0;
        ac->m_ResultAC = 0;
        ac->m_Result = 1;
        // FAKE: the block from m_PowerLv2Time to m_PowerLv2Active is written as one aggregate
        // (rates zero, set below), as if it were a sub-struct of ACWork.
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
    case 100: {
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            s32 out = 0;
            if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                out = Irand(ac->m_Params[3] - 1) + 1;
            }
            ac->m_Delay = 30.0f;
            ac->m_Timer = 1001;
            ac->m_OutputParams[0] = out;
            return 1;
        }
        ac->m_Timer = 1000;
    }
        // fallthrough
    case 1000: {
        ac->m_PowerLv2Time += FrameStep();
        s32 frame = static_cast<s32>(ac->m_PowerLv2Time);
        if (ac->m_PowerLv2MaxFrames < frame) {
            if (ac->m_OutputParams[0] < ac->m_Params[4]) {
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
            } else {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                if (ac->m_PowerLv2Gauge >= 100.0f) {
                    ac->m_ResultAC = 5;
                }
                ac->m_ResultCountAC++;
            }
            ac->m_Timer = 1002;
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
        ac->m_OutputParams[0] = val;
        if (!(ac->m_Flag & 1) && ac->m_PowerLv2Gauge >= 100.0f) {
            ac->m_OutputParams[0] = val + 1;
        }
        return 1;
    }
    case 1001:
        ac->m_Delay -= 1.0f;
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_OutputParams[0] < ac->m_Params[4]) {
            ac->m_Result = AC_RESULT_MISS;
            return 0;
        }
        ac->m_Result = AC_RESULT_SUCCESS;
        ac->m_ResultCountAC++;
        return 0;
    case 1002:
    case 1003:
        ac->m_PowerLv2EndWait = 30.0f;
        ac->m_DispFlags |= 1;
        ac->m_Timer = 1004;
        // fallthrough
    case 1004:
        ac->m_PowerLv2EndWait -= FrameStep();
        if (!(ac->m_PowerLv2EndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIPowerGaugeLv2* disp = g_BattleWork->m_UIManager->getUI<ui::UIPowerGaugeLv2>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::POWER_GAUGE_LV2_STATE_END;
            ac->m_Timer = 1005;
        }
        return 1;
    case 1005:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 0;
    default:
        return 1;
    }
}

// The command's result (ACWork::m_Result).
// 0x7100474af0
s32 PowerGaugeLv2Result() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one unless bit 0 of its display flags is
// set.
// 0x7100474b10
void PowerGaugeLv2Stop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & 1)) {
        ac->m_Timer = 1003;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
