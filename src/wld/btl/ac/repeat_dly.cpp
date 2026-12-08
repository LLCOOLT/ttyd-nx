// The mashed-button action command (unit ui/hud, entry 3 of the action command table at
// 0x7100ecefe0).

#include <cmath>
#include <cstring>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_repeat_dly.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

// 0x710046e030
template <>
UIRepeatDly* Manager::getUI<UIRepeatDly>() {
    return DynamicCast<UIRepeatDly>(m_UIs[UI_INDEX_REPEAT_DLY].get());
}

}  // namespace ui

namespace ac {

namespace {

s32 s_RepeatDlyRates[7] = {55, 50, 45, 40, 35, 30, 25};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x710046d910
s32 RepeatDlyMain() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 difficulty = ac->m_Difficulty;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIRepeatDly>()->start();
        ac->m_MashTimeLeft = 0.0f;
        ac->m_Result = 1;
        ac->m_ResultAC = 0;
        char name[0x100];
        strcpy(name, g_BattleWork->m_AC->m_Weapon->m_Name);
        if (data::g_WeaponACTable.m_Sorted != nullptr) {
            u32 hash = snd::fnd::CalcCrc32(name, 0);
            auto* found = snd::fnd::StringFind<data::WeaponAC>::Search(
                data::g_WeaponACTable.m_Sorted, data::g_WeaponACTable.m_Count, hash, name, 0);
            if (found != nullptr && (*found)->m_Data != nullptr) {
                data::WeaponAC* weaponAC = (*found)->m_Data;
                for (s32 i = 0; i < 7; i++) {
                    s_RepeatDlyRates[i] = weaponAC->m_Params[i][1];
                }
            }
        }
        ACWork* cur = g_BattleWork->m_AC;
        cur->m_MashToggle = 0;
        cur->m_MashWaitKey = 0;
        switch (cur->m_Params[0]) {
        case 2:
            cur->m_MashKey = BTLPAD_B;
            cur->m_MashKeys[0] = BTLPAD_B;
            cur->m_MashKeys[1] = BTLPAD_B;
            break;
        case 3:
            cur->m_MashKey = BTLPAD_X;
            cur->m_MashKeys[0] = BTLPAD_X;
            cur->m_MashKeys[1] = BTLPAD_X;
            break;
        case 4:
            cur->m_MashKey = BTLPAD_Y;
            cur->m_MashKeys[0] = BTLPAD_Y;
            cur->m_MashKeys[1] = BTLPAD_Y;
            break;
        case 5:
            cur->m_MashKey = BTLPAD_TRIGGERRIGHT;
            cur->m_MashKeys[0] = BTLPAD_TRIGGERRIGHT;
            cur->m_MashKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case 8:
            cur->m_MashKey = BTLPAD_A;
            cur->m_MashKeys[0] = BTLPAD_A;
            cur->m_MashKeys[1] = BTLPAD_A;
            break;
        case 9:
            cur->m_MashKey = BTLPAD_A;
            cur->m_MashKeys[0] = BTLPAD_A;
            cur->m_MashKeys[1] = BTLPAD_B;
            break;
        case 10:
            cur->m_MashKey = BTLPAD_X;
            cur->m_MashKeys[0] = BTLPAD_X;
            cur->m_MashKeys[1] = BTLPAD_Y;
            break;
        case 15: {
            cur->m_MashKey = BTLPAD_A;
            cur->m_MashKeys[0] = BTLPAD_A;
            cur->m_MashKeys[1] = BTLPAD_B;
            std::uniform_int_distribution<s32> dist(0, 29);
            cur->m_MashSwitchTime = static_cast<f32>(dist(math::g_RandomEngine) + 60);
            break;
        }
        case 16:
            cur->m_MashWaitKey = BTLPAD_A;
            cur->m_MashKey = BTLPAD_STICK_LEFT;
            cur->m_MashKeys[0] = BTLPAD_STICK_LEFT;
            cur->m_MashKeys[1] = BTLPAD_STICK_LEFT;
            break;
        }
        cur->m_MashGoal = static_cast<f32>(cur->m_Params[2]);
        cur->m_MashTimeLeft = static_cast<f32>(cur->m_Params[1]);
        cur->m_MashGoalSpeed = static_cast<f32>(cur->m_Params[3]) / 10.0f;
        if (cur->m_MashGoalSpeed != 0.0f) {
            std::uniform_int_distribution<s32> dist(0, 99);
            cur->m_MashGoal = static_cast<f32>(dist(math::g_RandomEngine));
        }
        cur->m_MashPressCount = 0;
        cur->m_MashGauge = static_cast<f32>(cur->m_Params[4]);
        cur->m_MashFillBase = cur->m_Params[5];
        cur->m_MashSoundDelay = 0xb2;
        cur->m_MashDecay = static_cast<f32>(cur->m_Params[6]) * 0.01f;
        if (cur->m_AutoSuccessCount > 0) {
            cur->m_AutoSuccessCount--;
            cur->m_MashFull = 1;
        } else {
            cur->m_MashFull = 0;
        }
        cur->m_OutputParams[0] = 0;
        ac->m_Timer = 99;
        return 1;
    }
    case 100:
        if (!(ac->m_Flags & AC_FLAG_AUTO) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_MashWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_MashWaitKey)) {
                return 1;
            }
        }
        ac->m_Timer = 1000;
        ac->m_OutputParams[0] = 1;
        // fallthrough
    case 1000: {
        switch (ac->m_Params[0]) {
        case 9:
        case 10:
            ac->m_MashKey = ac->m_MashKeys[ac->m_MashPressCount & 1];
            break;
        }
        bool pressed = false;
        if (!(ac->m_Flags & AC_FLAG_AUTO) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Params[0] == 16) {
                if (ac->m_MashToggle != 0) {
                    ac->m_MashToggle = 0;
                } else {
                    ac->m_MashToggle = 1;
                }
                ac->m_MashPressCount++;
                pressed = true;
            } else {
                if (ac->m_Params[0] == 15) {
                    ac->m_MashSwitchTime -= FrameStep();
                    if (ac->m_MashSwitchTime <= 0.0f) {
                        std::uniform_int_distribution<s32> dist(0, 29);
                        ac->m_MashSwitchTime = static_cast<f32>(dist(math::g_RandomEngine) + 60);
                        ac->m_MashKey = ac->m_MashKey == ac->m_MashKeys[0] ? ac->m_MashKeys[1] : ac->m_MashKeys[0];
                    }
                }
                if (g_BtlPads[0].m_Trigger[0] & ac->m_MashKey) {
                    ac->m_MashPressCount++;
                    pressed = true;
                }
            }
        }
        f32 remaining = FrameStep();
        if (remaining > 0.0f) {
            f32 rate = static_cast<f32>(ac->m_MashFillBase) * static_cast<f32>(s_RepeatDlyRates[difficulty]) * 0.01f;
            do {
                f32 step = std::fmin(remaining, 1.0f);
                if (ac->m_MashFull == 0) {
                    f32 gauge = ac->m_MashGauge + (pressed ? step * rate : 0.0f) - step * ac->m_MashDecay;
                    if (gauge <= 0.0f) {
                        gauge = 0.0f;
                    }
                    ac->m_MashGauge = gauge;
                    if (gauge >= 100.0f) {
                        ac->m_MashGauge = 100.0f;
                        ac->m_MashFull = 1;
                    }
                }
                if (ac->m_MashGoalSpeed != 0.0f) {
                    f32 goal = ac->m_MashGoal + step * ac->m_MashGoalSpeed;
                    ac->m_MashGoal = goal;
                    if (goal <= 0.0f) {
                        ac->m_MashGoal = 0.0f;
                        ac->m_MashGoalSpeed = -ac->m_MashGoalSpeed;
                    } else if (goal >= 100.0f) {
                        ac->m_MashGoal = 100.0f;
                        ac->m_MashGoalSpeed = -ac->m_MashGoalSpeed;
                    }
                }
                if (ac->m_MashWaitKey != 0 && !(g_BtlPads[0].m_Hold[0] & ac->m_MashWaitKey)) {
                    ac->m_MashTimeLeft = 0.0f;
                }
                remaining -= step;
            } while (remaining > 0.0f);
        }
        if (ac->m_MashTimeLeft > 0.0f) {
            ac->m_MashTimeLeft = std::fmax(ac->m_MashTimeLeft - FrameStep(), 0.0f);
        } else {
            ac->m_Result &= ~1;
            if (ac->m_MashGauge >= ac->m_MashGoal || ac->m_MashFull != 0) {
                ac->m_Result |= AC_RESULT_SUCCESS;
                ac->m_ResultAC = ac->m_MashGauge >= 100.0f ? 5 : 3;
            } else {
                ac->m_ResultAC = 2;
            }
            ac->m_Timer = 1002;
        }
        return 1;
    }
    case 1002:
        ac->m_MashEndWait = 30.0f;
        ac->m_Timer = 1003;
        return 1;
    case 1003:
        ac->m_MashEndWait -= FrameStep();
        if (!(ac->m_MashEndWait <= 0.0f)) {
            return 1;
        }
        {
            ui::UIRepeatDly* disp = g_BattleWork->m_UIManager->getUI<ui::UIRepeatDly>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::REPEAT_DLY_STATE_END;
            ac->m_Timer = 1004;
        }
        return 1;
    case 1004:
        ac->m_MainFunc = nullptr;
        ac->m_ResultFunc = nullptr;
        ac->m_DispFunc = nullptr;
        ac->m_StopFunc = nullptr;
        return 1;
    default:
        return 1;
    }
}

// The command's result (ACWork::m_Result).
// 0x710046e150
s32 RepeatDlyResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one.
// 0x710046e130
void RepeatDlyStop() {
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
