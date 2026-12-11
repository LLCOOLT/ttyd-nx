// The signal timing action command (unit ui/hud, entry 12 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_signal_timing.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100475984
template <>
UISignalTiming* Manager::getUI<UISignalTiming>() {
    return DynamicCast<UISignalTiming>(m_UIs[UI_INDEX_SIGNAL_TIMING].get());
}

}  // namespace ui

namespace ac {

namespace {

const u32 s_SignalButtons[4] = {BTLPAD_A, BTLPAD_B, BTLPAD_X, BTLPAD_Y};
const u32 s_SignalStickDirs[4] = {BTLPAD_STICK_UP, BTLPAD_STICK_DOWN, BTLPAD_STICK_LEFT, BTLPAD_STICK_RIGHT};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x71004751c0
s32 SignalTimingMain() {
    ACWork* ac = g_BattleWork->m_AC;
    for (;;) {
        switch (ac->m_Timer) {
        case 0: {
            ac->m_ResultAC = 0;
            ac->m_Result = 1;
            g_BattleWork->m_UIManager->getUI<ui::UISignalTiming>()->start();
            ac->m_SignalHits = 0;
            ac->m_SignalMisses = 0;
            ac->m_SignalStep = 0;
            ac->m_SignalIndex = 0;
            ac->m_SignalTime = 0.0f;
            ac->m_SignalInWindow = false;
            ac->m_OutputParams[0] = 0;
            ac->m_OutputParams[1] = 0;
            for (s32 i = 0; i < 5; i++) {
                ac->m_SignalResults[i] = 0;
            }
            ac->m_SignalDifficulty = g_BattleWork->m_AC->m_DifficultyLv;
            s32 count = ac->m_Params[0];
            if (ac->m_Params[4] == 1 || ac->m_Params[4] == 2) {
                for (s32 i = 0; i < count; i++) {
                    u32 key;
                    bool unique;
                    do {
                        std::uniform_int_distribution<s32> dist(0, 3);
                        s32 idx = dist(math::g_RandomEngine);
                        key = ac->m_Params[4] == 1 ? s_SignalStickDirs[idx] : s_SignalButtons[idx];
                        unique = true;
                        for (s32 j = 0; j < i; j++) {
                            if (ac->m_SignalKeys[j] == key) {
                                unique = false;
                            }
                        }
                    } while (!unique);
                    ac->m_SignalKeys[i] = key;
                }
            } else {
                for (s32 i = 0; i < count; i++) {
                    ac->m_SignalKeys[i] = BTLPAD_A;
                }
            }
            ac->m_SignalCurrentKey = ac->m_SignalKeys[0];
            ac->m_Timer = 99;
            return 1;
        }
        case 100: {
            if (ac->m_AutoSuccessCount > 0) {
                ac->m_AutoSuccessCount--;
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_Timer = 1002;
                continue;
            }
            s32 step = ac->m_SignalStep;
            s32 interval = ac->m_Params[2];
            ac->m_SignalEarlyStart = step * interval;
            ac->m_SignalWindowStart = step * interval;
            ac->m_SignalLateEnd = (step + 1) * interval - 1;
            ac->m_SignalWindowEnd = step * interval + ac->m_Params[7] + ac->m_Params[8] - 1;
            ac->m_SignalJudged = 0;
            ac->m_Timer = 1001;
            ac->m_SignalIndex++;
            ac->m_SignalNextFrame = ac->m_SignalIndex * interval - 1;
            break;
        }
        case 1000: {
            s32 interval = ac->m_Params[2];
            ac->m_SignalJudged = 0;
            ac->m_Timer = 1001;
            ac->m_SignalIndex++;
            ac->m_SignalNextFrame = ac->m_SignalIndex * interval - 1;
            break;
        }
        case 1001:
            break;
        case 1002:
            ac->m_Timer = 1003;
            return 1;
        case 1003:
            // Waits for SignalTimingStop (state 1004).
            return 1;
        case 1004:
            ac->m_DispFlags |= 1;
            ac->m_SignalInWindow = false;
            ac->m_SignalEndWait = 30.0f;
            ac->m_Timer = 1005;
            return 1;
        case 1005:
            ac->m_SignalEndWait -= FrameStep();
            if (ac->m_SignalEndWait > 0.0f) {
                return 1;
            }
            {
                ui::UISignalTiming* disp = g_BattleWork->m_UIManager->getUI<ui::UISignalTiming>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::SIGNAL_TIMING_STATE_END;
                ac->m_Timer = 1006;
            }
            return 1;
        case 1006:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_DispFunc = nullptr;
            ac->m_StopFunc = nullptr;
            return 1;
        default:
            return 1;
        }

        // case 100 / 1000 / 1001 body:
        ac->m_SignalTime += FrameStep();
        if (ac->m_SignalJudged == 0 && ac->m_SignalStep >= ac->m_Params[6] &&
            static_cast<s32>(ac->m_SignalTime) >= ac->m_SignalWindowStart &&
            static_cast<s32>(ac->m_SignalTime) <= ac->m_SignalWindowEnd) {
            ac->m_SignalInWindow = true;
        } else {
            ac->m_SignalInWindow = false;
        }

        u32 trig = g_BtlPads[0].m_Trigger[0];
        bool anyPressed = false;
        bool match = false;
        if (ac->m_Params[4] == 2) {
            if (trig & 0xfff00) {
                anyPressed = true;
                match = trig == ac->m_SignalCurrentKey;
            }
        } else if (trig & 0xf0f00) {
            if (ac->m_Params[4] == 0) {
                anyPressed = (trig & ac->m_SignalCurrentKey) != 0;
                match = anyPressed;
            } else if (ac->m_Params[4] != 1 || !(trig & 0xf00)) {
                anyPressed = true;
                match = (trig & ac->m_SignalCurrentKey) != 0;
            }
        }

        if (ac->m_SignalStep >= ac->m_Params[6]) {
            if ((ac->m_SignalHits + ac->m_SignalMisses < ac->m_Params[0]) && anyPressed && ac->m_SignalJudged == 0) {
                s32 frame = static_cast<s32>(ac->m_SignalTime);
                ac->m_SignalJudged = 1;
                if (ac->m_SignalWindowStart <= frame && frame <= ac->m_SignalWindowEnd && match) {
                    ac->m_SignalHits++;
                    ac->m_OutputParams[0] = ac->m_SignalHits;
                    ac->m_OutputParams[1] = 1;
                    if (ac->m_SignalStep < ac->m_Params[0] + ac->m_Params[6]) {
                        ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = 1;
                    }
                    ac->m_ResultAC = 3;
                    if (ac->m_SignalIndex >= ac->m_Params[0] + ac->m_Params[6] && (ac->m_Flag & 0x10)) {
                        ac->m_Timer = 1002;
                        ac->m_OutputParams[0] = ac->m_SignalHits;
                        ac->m_Result = ac->m_SignalHits >= ac->m_Params[3] ? AC_RESULT_SUCCESS : AC_RESULT_MISS;
                        ac->m_ResultAC = ac->m_SignalHits >= ac->m_Params[3] ? 3 : 2;
                        return 1;
                    }
                } else if (ac->m_SignalStep < ac->m_Params[0] + ac->m_Params[6]) {
                    if (ac->m_SignalEarlyStart <= frame) {
                        ac->m_SignalMisses++;
                        ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = -1;
                        ac->m_ResultAC = !match ? 4 : (frame <= ac->m_SignalWindowEnd ? 1 : 2);
                        ac->m_OutputParams[1] = -1;
                    } else {
                        ac->m_SignalJudged = 0;
                    }
                }
            }
        }
        if (ac->m_SignalJudged == 0 && static_cast<s32>(ac->m_SignalTime) > ac->m_SignalWindowEnd) {
            ac->m_SignalJudged = 1;
            ac->m_OutputParams[1] = -1;
            if (ac->m_SignalStep >= ac->m_Params[6] && ac->m_SignalStep < ac->m_Params[0] + ac->m_Params[6]) {
                ac->m_SignalMisses++;
                ac->m_SignalResults[ac->m_SignalStep - ac->m_Params[6]] = -1;
                ac->m_ResultAC = 2;
            }
        }
        if (ac->m_SignalJudged != 0) {
            s32 total = ac->m_Params[0] + ac->m_Params[6];
            if (ac->m_SignalStep < total && ++ac->m_SignalStep < total) {
                s32 step = ac->m_SignalStep;
                s32 interval = ac->m_Params[2];
                ac->m_SignalWindowStart = step * interval;
                ac->m_SignalLateEnd = (step + 1) * interval - 1;
                ac->m_SignalEarlyStart = step * interval - 10;
                ACWork* cur = g_BattleWork->m_AC;
                ac->m_SignalWindowEnd = step * interval + cur->m_Params[7] + cur->m_Params[8] - 1;
                ac->m_SignalJudged = 0;
                if (step >= ac->m_Params[6]) {
                    ac->m_SignalCurrentKey = ac->m_SignalKeys[step - ac->m_Params[6]];
                }
            }
        }
        if (ac->m_SignalIndex * ac->m_Params[2] > static_cast<s32>(ac->m_SignalTime)) {
            return 1;
        }
        if (ac->m_SignalIndex < ac->m_Params[0] + ac->m_Params[6]) {
            ac->m_Timer = 1000;
            continue;
        }
        ac->m_Timer = 1002;
        ac->m_OutputParams[0] = ac->m_SignalHits;
        ac->m_Result = ac->m_SignalHits >= ac->m_Params[3] ? AC_RESULT_SUCCESS : AC_RESULT_MISS;
    }
}

// The command's result (ACWork::m_Result).
// 0x7100475a90
s32 SignalTimingResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command: moves its step to the stopping one.
// 0x7100475ab0
void SignalTimingStop() {
    g_BattleWork->m_AC->m_Timer = 1004;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
