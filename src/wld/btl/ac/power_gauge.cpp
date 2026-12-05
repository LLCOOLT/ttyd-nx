// The held power gauge action command (unit ui/hud, entry 10 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_power_gauge.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100475064
template <>
UIPowerGauge* Manager::getUI<UIPowerGauge>() {
    return DynamicCast<UIPowerGauge>(m_UIs[UI_INDEX_POWER_GAUGE].get());
}

}  // namespace ui

namespace ac {

namespace {

// The chance in a hundred that a command played by itself succeeds (none).
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100474b40
s32 PowerGaugeMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0:
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>()->start();
        ac->m_PowerTime = 0.0f;
        ac->m_PowerGauge = 0.0f;
        ac->m_PowerFillTime = 0.0f;
        ac->m_OutputParams[0] = 0;
        ac->m_PowerMaxFrames = ac->m_Params[1] + ac->m_Params[2];
        ac->m_Result = 1;
        ac->m_ResultAC = 0;
        ac->m_Timer = 99;
        switch (ac->m_Params[0]) {
        case 0:
            ac->m_PowerKeys = BTLPAD_TRIGGERLEFT | BTLPAD_TRIGGERRIGHT;
            ac->m_PowerStep = 1;
            ac->m_PowerHoldMode = 1;
            ac->m_OutputParams[0] = 1;
            break;
        case 2:
            // Press and release: nothing is shown as held until the key goes down.
            ac->m_PowerKeys = BTLPAD_A;
            ac->m_PowerStep = 0;
            ac->m_PowerHoldMode = 0;
            break;
        case 3:
            ac->m_PowerKeys = BTLPAD_TRIGGERRIGHT;
            ac->m_PowerStep = 0;
            ac->m_PowerHoldMode = 0;
            break;
        case 1:
        default:
            ac->m_PowerKeys = BTLPAD_A;
            ac->m_PowerStep = 1;
            ac->m_PowerHoldMode = 1;
            ac->m_OutputParams[0] = 1;
            break;
        }
        return 1;
    case 100: {
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            ac->m_PowerAutoResult = dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE ? 1 : 0;
            ac->m_Delay = 30.0f;
            ac->m_Timer = 1002;
            ac->m_OutputParams[0] = 1;
            return 1;
        }
        ac->m_Timer = ac->m_PowerHoldMode == 0 ? 1000 : 1001;
    }
        // fallthrough
    case 1000:
    case 1001: {
        ac->m_PowerTime += FrameStep();
        switch (ac->m_PowerStep) {
        case 0:
            // Waiting for a press-and-release command's key to go down.
            if (ac->m_PowerHoldMode != 0) {
                break;
            }
            if (g_BtlPads[0].m_Hold[0] & ac->m_PowerKeys) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerStep = 1;
                ac->m_Timer = 1001;
                ac->m_OutputParams[0] = 1;
            }
            break;
        case 1:
            if (ac->m_PowerHoldMode != 0) {
                if ((g_BtlPads[0].m_Hold[0] & ac->m_PowerKeys) && (g_BtlPads[0].m_Trigger[0] & ac->m_PowerKeys)) {
                    ac->m_PowerStep = 2;
                }
            } else {
                if (!(g_BtlPads[0].m_Hold[0] & ac->m_PowerKeys) && (g_BtlPads[0].m_Up[0] & ac->m_PowerKeys)) {
                    ac->m_PowerStep = 2;
                }
            }
            break;
        }
        if (!(ac->m_Flag & 1) || ac->m_PowerStep == 1) {
            ac->m_PowerFillTime += (static_cast<f32>(ac->m_Params[5]) / 100.0f) * FrameStep();
        }
        if (ac->m_Timer == 1000) {
            if (ac->m_PowerTime > 120.0f) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerGauge = 0.0f;
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_Timer = 1003;
                ac->m_OutputParams[0] = 2;
                return 1;
            }
            if (ac->m_PowerTime <= static_cast<f32>(ac->m_Params[1])) {
                ac->m_PowerGauge = IntplValue(0.0f, 100.0f, ac->m_Params[3],
                                              static_cast<s32>(ac->m_PowerFillTime), ac->m_Params[1], false);
                if (ac->m_PowerGauge > 100.0f) {
                    ac->m_PowerGauge = 100.0f;
                }
            }
        } else {
            if (static_cast<s32>(ac->m_PowerTime) > ac->m_PowerMaxFrames) {
                ac->m_PowerTime = 0.0f;
                ac->m_PowerGauge = 101.0f;
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_Timer = 1003;
                return 1;
            }
            if (ac->m_PowerTime <= static_cast<f32>(ac->m_Params[1])) {
                ac->m_PowerGauge = IntplValue(0.0f, 100.0f, ac->m_Params[3],
                                              static_cast<s32>(ac->m_PowerFillTime), ac->m_Params[1], false);
                if (ac->m_PowerGauge > 100.0f) {
                    ac->m_PowerGauge = 100.0f;
                }
            } else {
                ac->m_PowerGauge = 100.0f;
            }
        }
        if (ac->m_PowerStep == 2) {
            if (ac->m_PowerGauge >= static_cast<f32>(ac->m_Params[4])) {
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_ResultCountAC++;
            } else {
                ac->m_Result = AC_RESULT_MISS;
                switch (ac->m_Params[0]) {
                case 0:
                case 1:
                    ac->m_ResultAC = 1;
                    break;
                case 2:
                case 3:
                    ac->m_ResultAC = 2;
                    break;
                }
            }
            ac->m_Timer = 1003;
        }
        return 1;
    }
    case 1002:
        ac->m_Delay -= 1.0f;
        if (!(ac->m_Delay < 0.0f)) {
            return 1;
        }
        if (ac->m_PowerAutoResult != 0) {
            ac->m_ResultCountAC++;
        }
        ac->m_Result = AC_RESULT_SUCCESS;
        ac->m_DispFlags |= 1;
        ac->m_PowerEndWait = 60.0f;
        ac->m_Timer = 1005;
        return 0;
    case 1003:
        ac->m_Timer = 1004;
        // fallthrough
    case 1004:
        ac->m_DispFlags |= 1;
        g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>()->m_State = ui::POWER_GAUGE_STATE_STOPPED;
        ac->m_PowerEndWait = 30.0f;
        ac->m_Timer = 1005;
        // fallthrough
    case 1005:
        ac->m_PowerEndWait -= FrameStep();
        if (!(ac->m_PowerEndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIPowerGauge* disp = g_BattleWork->m_UIManager->getUI<ui::UIPowerGauge>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::POWER_GAUGE_STATE_END;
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

// The command's result (ACWork::m_Result).
// 0x7100475170
s32 PowerGaugeResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one unless bit 0 of its display flags is
// set.
// 0x7100475190
void PowerGaugeStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & 1)) {
        ac->m_Timer = 1004;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
