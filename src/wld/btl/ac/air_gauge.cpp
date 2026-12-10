// The air gauge action command (unit ui/hud, entry 8 of the action command table at
// 0x7100ecefe0).

#include <cmath>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_air_gauge.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

// 0x71004739e4
template <>
UIAirGauge* Manager::getUI<UIAirGauge>() {
    return DynamicCast<UIAirGauge>(m_UIs[UI_INDEX_AIR_GAUGE].get());
}

}  // namespace ui

namespace ac {

namespace {

// The chance in a hundred that a command played by itself succeeds (none).
const s32 AUTO_SUCCESS_RATE = 0;

struct AirGaugeDecayEntry {
    s32 frame;
    f32 rate;
    bool mashing;
};

AirGaugeDecayEntry s_AirGaugeDecayTable[] = {
    {0, 0.0f, true},
    {20, 1.0f, true},
    {40, 1.0f, true},
    {80, 0.0f, false},
    {-1, -1.0f, false},
};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x71004734c0
s32 AirGaugeMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0:
        g_BattleWork->m_UIManager->getUI<ui::UIAirGauge>()->start();
        ac->m_AirTime = 0.0f;
        ac->m_AirGauge = 0.0f;
        ac->m_AirPressCount = 0;
        ac->m_AirIdleTime = 0.0f;
        ac->m_AirMashing = false;
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[1] = 0;
        ac->m_OutputParams[2] = 0;
        ac->m_Result = 1;
        ac->m_ResultAC = 0;
        ac->m_Timer = 99;
        return 1;
    case 100:
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            std::uniform_int_distribution<s32> dist(0, 99);
            if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                s32 level = Irand(ac->m_Params[2] - 1);
                ac->m_OutputParams[0] = level + 1;
                s32 gauge;
                switch (level) {
                case 0:
                    gauge = ac->m_Params[3] - 1;
                    break;
                case 1:
                    gauge = ac->m_Params[4] - 1;
                    break;
                case 2:
                    gauge = ac->m_Params[5] - 1;
                    break;
                default:
                    gauge = ac->m_Params[5] + 1;
                    break;
                }
                ac->m_Delay = static_cast<f32>(gauge);
            } else {
                ac->m_OutputParams[0] = 0;
                ac->m_Delay = static_cast<f32>(ac->m_Params[3] / 2);
            }
            ac->m_OutputParams[2] = 100;
            ac->m_Timer = 1001;
            return 1;
        }
        ac->m_Timer = 1000;
        // fallthrough
    case 1000: {
        f32 remaining = FrameStep();
        bool canPress = true;
        while (remaining > 0.0f) {
            f32 step = std::fmin(remaining, 1.0f);
            ac->m_AirTime += step;
            if (g_BtlPads[0].m_Hold[0] & BTLPAD_A) {
                ac->m_OutputParams[1] = 1;
                if ((g_BtlPads[0].m_Trigger[0] & BTLPAD_A) && canPress) {
                    canPress = false;
                    ac->m_AirPressCount++;
                    ac->m_AirIdleTime = 0.0f + step;
                } else {
                    ac->m_AirIdleTime += step;
                }
            } else {
                ac->m_OutputParams[1] = 0;
            }
            ACWork* cur = g_BattleWork->m_AC;
            s32 idleFrame = static_cast<s32>(cur->m_AirIdleTime);
            f32 gain = static_cast<f32>(cur->m_Params[7]) / 100.0f;
            s_AirGaugeDecayTable[1].rate = static_cast<f32>(cur->m_Params[8]) / 100.0f;
            s_AirGaugeDecayTable[2].rate = static_cast<f32>(cur->m_Params[9]) / 100.0f;
            AirGaugeDecayEntry* entry = s_AirGaugeDecayTable;
            while (entry->frame < idleFrame) {
                entry++;
                if (entry->frame < 0) {
                    cur->m_AirMashing = false;
                    goto apply_gain;
                }
            }
            if (entry->frame > 0) {
                cur->m_AirMashing = entry->mashing;
                gain -= IntplValue(entry[-1].rate, entry->rate, 0,
                                   static_cast<s32>(cur->m_AirIdleTime -
                                                    static_cast<f32>(entry[-1].frame)),
                                   entry->frame - entry[-1].frame, false);
            } else if (entry->frame >= 0) {
                cur->m_AirMashing = true;
            } else {
                cur->m_AirMashing = false;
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
        if (ac->m_Params[1] <= static_cast<s32>(ac->m_AirTime)) {
            if (ac->m_AirPressCount == 0) {
                ac->m_OutputParams[0] = 0;
                ac->m_OutputParams[2] = 0;
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 4;
            } else {
                ac->m_ResultCountAC++;
                if (ac->m_AirGauge <= 0.0f) {
                    ac->m_OutputParams[0] = 0;
                    ac->m_OutputParams[2] = 0;
                    ac->m_Result = AC_RESULT_MISS;
                    ac->m_ResultAC = 4;
                } else {
                    ac->m_Result = AC_RESULT_SUCCESS;
                    ac->m_ResultAC = 3;
                    f32 gauge = ac->m_AirGauge;
                    if (gauge < static_cast<f32>(ac->m_Params[3])) {
                        ac->m_OutputParams[0] = 1;
                    } else if (ac->m_Params[2] > 2 && gauge >= static_cast<f32>(ac->m_Params[4])) {
                        if (ac->m_Params[2] > 3 && gauge >= static_cast<f32>(ac->m_Params[5])) {
                            if (ac->m_Params[2] > 4 && gauge >= static_cast<f32>(ac->m_Params[6])) {
                                ac->m_OutputParams[0] = 5;
                            } else {
                                ac->m_OutputParams[0] = 4;
                            }
                        } else {
                            ac->m_OutputParams[0] = 3;
                        }
                    } else {
                        ac->m_OutputParams[0] = 2;
                    }
                    ac->m_OutputParams[2] = static_cast<s32>(gauge);
                }
            }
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
        ac->m_AirEndWait = 30.0f;
        ac->m_Timer = 1003;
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

// The command's result (ACWork::m_Result).
// 0x7100473af0
s32 AirGaugeResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one.
// 0x7100473b10
void AirGaugeStop() {
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
