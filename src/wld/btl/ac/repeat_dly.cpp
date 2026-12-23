// The mashed-button action command (entry 3 of the action command table).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_repeat_dly.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIRepeatDly* Manager::getUI<UIRepeatDly>() {
    return DynamicCast<UIRepeatDly>(m_UIs[UI_INDEX_REPEAT_DLY].get());
}

}  // namespace ui

namespace ac {

namespace {

/**
 * How fast the gauge falls back at each of its steps; the weapon's action command data (WeaponAC) replaces
 * them.
 */
s32 s_RepeatDlyRates[7] = {55, 50, 45, 40, 35, 30, 25};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

/** A random whole number from 0 to `count` - 1. */
inline s32 RandomInt(s32 count) {
    std::uniform_int_distribution<s32> dist(0, count - 1);
    return dist(math::g_RandomEngine);
}

}  // namespace

void RepeatDlyStop();

/** Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise. */
s32 RepeatDlyMain() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 difficulty = ac->m_Difficulty;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UIRepeatDly>()->start();
        ac->m_MashTimeLeft = 0.0f;
        ac->m_Result = ACSTATUS_WAIT;
        ac->m_ResultAC = 0;
        ACWork* cur = g_BattleWork->m_AC;
        char name[0x100];
        strcpy(name, cur->m_Weapon->m_Name);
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
        cur->m_MashToggle = 0;
        cur->m_MashWaitKey = 0;
        switch (cur->m_Params[0]) {
        case 2:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_B;
            break;
        case 3:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_X;
            break;
        case 4:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_Y;
            break;
        case 5:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_TRIGGERRIGHT;
            break;
        case 11:
            cur->m_MashKey = cur->m_MashKeys[0] = BTLPAD_A;
            cur->m_MashKeys[1] = BTLPAD_B;
            break;
        case 12:
            cur->m_MashKey = cur->m_MashKeys[0] = BTLPAD_X;
            cur->m_MashKeys[1] = BTLPAD_Y;
            break;
        case 16:
            cur->m_MashKey = cur->m_MashKeys[0] = BTLPAD_A;
            cur->m_MashKeys[1] = BTLPAD_B;
            cur->m_MashSwitchTime = static_cast<f32>(RandomInt(30) + 60);
            break;
        case 8:
            cur->m_MashWaitKey = BTLPAD_A;
            // fallthrough
        case 6:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_STICK_LEFT;
            break;
        default:
            cur->m_MashKey = cur->m_MashKeys[0] = cur->m_MashKeys[1] = BTLPAD_A;
            break;
        }
        cur->m_MashTimeLeft = static_cast<f32>(cur->m_Params[1]);
        cur->m_MashGoal = static_cast<f32>(cur->m_Params[2]);
        cur->m_MashGoalSpeed = static_cast<f32>(cur->m_Params[3]) / 10.0f;
        if (cur->m_MashGoalSpeed != 0.0f) {
            cur->m_MashGoal = static_cast<f32>(RandomInt(100));
        }
        cur->m_MashPressCount = 0;
        cur->m_MashGauge = static_cast<f32>(cur->m_Params[7]);
        cur->m_MashFillBase = cur->m_Params[5];
        cur->m_MashDecay = static_cast<f32>(cur->m_Params[6]) * 0.01f;
        cur->m_MashSoundDelay = 0xb2;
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
            if (ac->m_MashWaitKey != 0 && BtlPadCheckNow(ac->m_MashWaitKey) == 0) {
                return 1;
            }
        }
        ac->m_Timer = 1000;
        ac->m_OutputParams[0] = 1;
        // fallthrough
    case 1000: {
        bool pressed = false;
        switch (ac->m_Params[0]) {
        case 11:
        case 12:
            ac->m_MashKey = (ac->m_MashPressCount & 1) ? ac->m_MashKeys[1] : ac->m_MashKeys[0];
            // fallthrough
        default:
            if (!(ac->m_Flags & AC_FLAG_AUTO) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (ac->m_MashKey & g_BtlPads[0].m_Trigger[0]) {
                    pressed = true;
                }
            }
            break;
        // Types 9 and 10 fill the gauge by themselves, a press every frame.
        case 9:
            if (ac->m_MashToggle != 0) {
                ac->m_MashToggle = 0;
                pressed = true;
            } else {
                ac->m_MashToggle = 1;
                pressed = true;
            }
            break;
        case 10:
            if (ac->m_MashToggle != 0) {
                ac->m_MashToggle = 0;
                pressed = true;
            } else {
                ac->m_MashToggle = 1;
                pressed = true;
            }
            break;
        case 16:
            ac->m_MashSwitchTime -= FrameStep();
            if (ac->m_MashSwitchTime <= 0.0f) {
                ac->m_MashSwitchTime = static_cast<f32>(RandomInt(30) + 60);
                if (ac->m_MashKey == ac->m_MashKeys[0]) {
                    ac->m_MashKey = ac->m_MashKeys[1];
                } else {
                    ac->m_MashKey = ac->m_MashKeys[0];
                }
            }
            if (ac->m_MashKey & g_BtlPads[0].m_Trigger[0]) {
                pressed = true;
            }
            break;
        }
        if (pressed) {
            ac->m_MashPressCount++;
        }
        f32 remaining = FrameStep();
        if (remaining > 0.0f) {
            do {
                f32 step = std::fmin(remaining, 1.0f);
                if (ac->m_MashFull == 0) {
                    if (pressed) {
                        ac->m_MashGauge += step * (static_cast<f32>(ac->m_MashFillBase) *
                                                   static_cast<f32>(s_RepeatDlyRates[difficulty]) * 0.01f);
                    }
                    ac->m_MashGauge -= step * ac->m_MashDecay;
                    if (ac->m_MashGauge <= 0.0f) {
                        ac->m_MashGauge = 0.0f;
                    }
                    if (ac->m_MashGauge >= 100.0f) {
                        ac->m_MashGauge = 100.0f;
                        ac->m_MashFull = 1;
                    }
                }
                if (ac->m_MashGoalSpeed != 0.0f) {
                    ac->m_MashGoal += step * ac->m_MashGoalSpeed;
                    if (ac->m_MashGoal <= 0.0f) {
                        ac->m_MashGoal = 0.0f;
                        ac->m_MashGoalSpeed = -ac->m_MashGoalSpeed;
                    } else if (ac->m_MashGoal >= 100.0f) {
                        ac->m_MashGoal = 100.0f;
                        ac->m_MashGoalSpeed = -ac->m_MashGoalSpeed;
                    }
                }
                // FAKE: BtlPadCheckNow is only inlined at the link.
                if (ac->m_MashWaitKey != 0 && BtlPadCheckNow(ac->m_MashWaitKey) == 0) {
                    ac->m_MashTimeLeft = 0.0f;
                }
                remaining -= step;
            } while (remaining > 0.0f);
        }
        if (ac->m_MashTimeLeft > 0.0f) {
            ac->m_MashTimeLeft = std::max(ac->m_MashTimeLeft - FrameStep(), 0.0f);
        } else {
            ac->m_Result &= ~1;
            if (ac->m_MashGauge >= ac->m_MashGoal || ac->m_MashFull != 0) {
                ac->m_Result |= AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                if (ac->m_MashGauge >= 100.0f) {
                    ac->m_ResultAC = 5;
                }
            } else {
                ac->m_ResultAC = 2;
            }
            RepeatDlyStop();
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
        if (ac->m_MashEndWait <= 0.0f) {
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

/** The command's result (ACWork::m_Result). */
s32 RepeatDlyResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command: moves its step to the stopping one. */
void RepeatDlyStop() {
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
