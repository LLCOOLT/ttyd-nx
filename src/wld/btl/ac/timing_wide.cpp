// The wide timing action command (unit ui/hud_3, entry 1 of the action command table at
// 0x7100ecefe0).

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_timing_wide.h"
#include "wld/system.h"
#include "pouch/pouch.h"
#include "math/random.h"

namespace wld {
namespace btl {
namespace ui {

// 0x71004c0ad0
template <>
UITimingWide* Manager::getUI<UITimingWide>() {
    return DynamicCast<UITimingWide>(m_UIs[UI_INDEX_TIMING_WIDE].get());
}

}  // namespace ui

namespace ac {

// The command's main: m_Params[1] is its last frame, m_Params[2] and m_Params[3] the window the
// key is to be pressed in. 0 once it is finished.
// 0x71004c06b0
s32 TimingWideMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 0: {
        g_BattleWork->m_UIManager->getUI<ui::UITimingWide>()->start();
        ac->m_TimingWideTime = 0.0f;
        ac->m_ResultAC = 0;
        s32 kind = ac->m_Params[0];
        if (static_cast<u32>(kind) < 6) {
            // The key of each kind and how it is to be pressed (-1 let go, 1 pressed, 0 released);
            // clang makes the switch the tables at 0x7100d29670 and 0x7100d29688.
            switch (kind) {
            case 0: ac->m_TimingWideKey = BTLPAD_STICK_LEFT; ac->m_TimingWideKeyMode = 0; break;
            case 1: ac->m_TimingWideKey = BTLPAD_STICK_RIGHT; ac->m_TimingWideKeyMode = 0; break;
            case 2: ac->m_TimingWideKey = BTLPAD_STICK_LEFT; ac->m_TimingWideKeyMode = -1; break;
            case 3: ac->m_TimingWideKey = BTLPAD_STICK_RIGHT; ac->m_TimingWideKeyMode = -1; break;
            case 4: ac->m_TimingWideKey = BTLPAD_STICK_LEFT; ac->m_TimingWideKeyMode = 0; break;
            case 5: ac->m_TimingWideKey = BTLPAD_A; ac->m_TimingWideKeyMode = 1; break;
            }
        } else {
            ac->m_TimingWideKey = BTLPAD_STICK_LEFT;
            ac->m_TimingWideKeyMode = 0;
        }
        ac->m_OutputParams[0] = 0;
        ac->m_OutputParams[1] = 0;
        ac->m_OutputParams[2] = 0;
        ac->m_Timer = 99;
        ac->m_Result = 1;
        return 1;
    }
    case 100:
        if (!(ac->m_Flags & AC_FLAG_AUTO) || !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            ac->m_TimingWideDisp = 1;
            ac->m_Timer = ac->m_Params[0] == 4 ? 1000 : 1001;
            return 1;
        } else {
            // A confused unit presses at random.
            // BUG: the roll is 0 to 99, so this never succeeds.
            if (math::Randi(99) < 0) {
                ac->m_Delay = Irand(ac->m_Params[3] - ac->m_Params[2]) + ac->m_Params[2];
            } else {
                ac->m_Delay = 0.0f;
                if (ac->m_Params[2] > 0) {
                    ac->m_Delay = Irand(ac->m_Params[2]);
                }
                if (ac->m_Delay <= 0.0f) {
                    ac->m_Delay = ac->m_Params[1] + 2;
                }
            }
            ac->m_Timer = 1002;
            ac->m_TimingWideDisp = 2;
            return 1;
        }
        break;
    case 1000:
        // Kind 4 waits for the key first.
        if (ac->m_TimingWideKey & g_BtlPads[0].m_Trigger[0]) {
            ac->m_OutputParams[1] = 1;
            ac->m_Timer = 1001;
        }
        return 1;
    case 1001: {
        f32 time = pouch::g_PouchData->fieldTimeStep + ac->m_TimingWideTime;
        ac->m_TimingWideTime = time;
        s32 frame = static_cast<s32>(time);
        if (frame > ac->m_Params[1]) {
            ac->m_Result = AC_RESULT_MISS;
            ac->m_ResultAC = 2;
            ac->m_Timer = 1004;
            ac->m_TimingWideDisp = 4;
            if (!(ac->m_Flag & 8)) {
                return 1;
            }
            ac->m_Timer = 1003;
            ac->m_TimingWideDisp = 3;
            return 1;
        } else {
            bool pressed;
            if (ac->m_TimingWideKeyMode == 1) {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Trigger[0]) != 0;
            } else if (ac->m_TimingWideKeyMode == -1) {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Up[0]) != 0;
            } else {
                pressed = (ac->m_TimingWideKey & g_BtlPads[0].m_Hold[0]) == 0;
            }
            if (frame < ac->m_Params[2] || frame >= ac->m_Params[3]) {
                ac->m_OutputParams[2] = 0;
                FAKE_VALUE(pressed);  // FAKE: main tests the bool here with tbz #0, not cbz
                if (!pressed) {
                    return 1;
                }
                ac->m_Result = AC_RESULT_MISS;
                ac->m_OutputParams[0] = -1;
                s32 early = frame;
                FAKE_VALUE(early);  // FAKE: keeps jump threading from splitting the out-of-window path
                if (ac->m_Params[2] > early) {
                    ac->m_ResultAC = 1;
                } else {
                    ac->m_ResultAC = 2;
                }
            } else {
                ac->m_OutputParams[2] = 1;
                if (!pressed) {
                    return 1;
                }
                ac->m_OutputParams[0] = 1;
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultCountAC++;
                ac->m_ResultAC = 3;
            }
        }
        ac->m_Timer = 1004;
        ac->m_TimingWideDisp = 4;
        if (!(ac->m_Flag & 8)) {
            return 1;
        }
        ac->m_Timer = 1003;
        ac->m_TimingWideDisp = 3;
        return 1;
    }
    case 1002: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 cur = ac->m_TimingWideTime;
        f32 wait = ac->m_Delay;
        f32 time = step + cur;
        ac->m_TimingWideTime = time;
        f32 delay = wait - pouch::g_PouchData->fieldTimeStep;
        s32 frame = static_cast<s32>(time);
        ac->m_Delay = delay;
        if (frame > ac->m_Params[1]) {
            ac->m_Result = AC_RESULT_MISS;
            return 0;
        }
        if (!(delay < 0.0f)) {
            return 1;
        }
        if (frame >= ac->m_Params[2] && frame < ac->m_Params[3]) {
            ac->m_Result = AC_RESULT_SUCCESS;
            ac->m_ResultCountAC++;
            ac->m_OutputParams[0] = 1;
            return 0;
        }
        ac->m_Result = AC_RESULT_MISS;
        ac->m_OutputParams[0] = -1;
        return 0;
    }
    case 1003:
        return 1;
    case 1004: {
        ac->m_TimingWideEndWait = 60.0f;
        ac->m_Timer = 1005;
        ui::UITimingWide* display = g_BattleWork->m_UIManager->getUI<ui::UITimingWide>();
        if (g_BattleWork->m_AC->m_Params[4] < 0) {
            display->m_CloseSpeed = 12.0f;
        }
        display->m_State = ui::TIMING_WIDE_STATE_END;
        ac->m_TimingWideDisp = 5;
    }
    // fall through
    case 1005:
        ac->m_TimingWideEndWait -= pouch::g_PouchData->fieldTimeStep;
        if (!(ac->m_TimingWideEndWait <= 0.0f)) {
            return 1;
        }
        ac->m_Timer = 1006;
        ac->m_TimingWideDisp = 6;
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


// The action command's result (ACWork::m_Result).
s32 TimingWideResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void TimingWideStop() {
    g_BattleWork->m_AC->m_Timer = 1004;
}

// No copy in main: inlined at the link into MonosiriTargetMain (another file).
f32 GetFrameStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
