// The buttons-in-order action command (unit ui/hud, entry 9 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_button_down.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100474384
template <>
UIButtonDown* Manager::getUI<UIButtonDown>() {
    return DynamicCast<UIButtonDown>(m_UIs[UI_INDEX_BUTTON_DOWN].get());
}

}  // namespace ui

namespace ac {

namespace {

const s32 AUTO_SUCCESS_RATE = 0;

const u32 s_ButtonDownKeys[7] = {
    BTLPAD_A, BTLPAD_B, BTLPAD_X, BTLPAD_Y, BTLPAD_TRIGGERLEFT, BTLPAD_TRIGGERRIGHT, 0xc000,
};

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

}  // namespace

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100473b30
s32 ButtonDownMain() {
    ACWork* ac = g_BattleWork->m_AC;
    for (;;) {
        switch (ac->m_Timer) {
        case 0: {
            ac->m_ResultAC = 0;
            ac->m_Result = 1;
            ac->m_OutputParams[0] = 0;
            g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>()->start();
            for (s32 i = 0; i < 13; i++) {
                ac->m_ButtonDownKeys[i] = 0;
                ac->m_ButtonDownResults[i] = 0;
            }
            s32 streak = 0;
            u32 prevKey = 1;
            for (s32 i = 0; i < ac->m_Params[2]; i++) {
                u32 key = 0;
                switch (ac->m_Params[3]) {
                case -4: {
                    std::uniform_int_distribution<s32> dist(0, 99);
                    key = dist(math::g_RandomEngine) < streak * 40 + 50 ? BTLPAD_B : BTLPAD_X;
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    if (key == prevKey) {
                        streak = prevKey == BTLPAD_B ? streak - 1 : streak + 1;
                        continue;
                    }
                    streak = 0;
                    prevKey = key;
                    break;
                }
                case -3:
                    if (ac->m_Flag & 4) {
                        std::uniform_int_distribution<s32> dist(0, 3);
                        key = s_ButtonDownKeys[dist(math::g_RandomEngine)];
                        ac->m_ButtonDownKeys[i] = key;
                        ac->m_ButtonDownResults[i] = 0;
                        if (key == prevKey) {
                            streak++;
                            if (streak >= 4) {
                                streak = 0;
                            }
                            if (streak != 0 && key == prevKey) {
                                do {
                                    key = s_ButtonDownKeys[dist(math::g_RandomEngine)];
                                } while (key == prevKey);
                                ac->m_ButtonDownKeys[i] = key;
                                streak = 0;
                            }
                        } else {
                            streak = 0;
                        }
                        prevKey = key;
                    } else {
                        bool unique;
                        do {
                            std::uniform_int_distribution<s32> dist(0, 3);
                            key = s_ButtonDownKeys[dist(math::g_RandomEngine)];
                            unique = true;
                            for (s32 j = i - 1; j >= 0; j--) {
                                if (ac->m_ButtonDownKeys[j] == key) {
                                    unique = false;
                                }
                            }
                        } while (!unique);
                        ac->m_ButtonDownKeys[i] = key;
                        ac->m_ButtonDownResults[i] = 0;
                        prevKey = key;
                        streak = 0;
                    }
                    break;
                case -2: {
                    std::uniform_int_distribution<s32> dist(0, 99);
                    key = dist(math::g_RandomEngine) < streak * 20 + 50 ? BTLPAD_A : BTLPAD_B;
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    if (key == prevKey) {
                        streak = prevKey == BTLPAD_A ? streak - 1 : streak + 1;
                        continue;
                    }
                    streak = 0;
                    prevKey = key;
                    break;
                }
                default: {
                    bool unique;
                    do {
                        std::uniform_int_distribution<s32> dist(0, 6);
                        key = s_ButtonDownKeys[dist(math::g_RandomEngine)];
                        unique = true;
                        for (s32 j = i - 1; j >= 0; j--) {
                            if (ac->m_ButtonDownKeys[j] == key) {
                                unique = false;
                            }
                        }
                    } while (!unique);
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    prevKey = key;
                    streak = 0;
                    break;
                }
                }
            }
            ac->m_Timer = 99;
            return 1;
        }
        case 100:
            ac->m_Timer = 1000;
            ac->m_ButtonDownIndex = 0;
            ac->m_ButtonDownTimeLeft = static_cast<f32>(ac->m_Params[0]);
            // fallthrough
        case 1000:
            if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (ac->m_Flags & AC_FLAG_DELAY) {
                    ac->m_Delay -= FrameStep();
                    if (ac->m_Delay >= 0.0f) {
                        return 1;
                    }
                }
                std::uniform_int_distribution<s32> dist(0, 99);
                if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
                    ac->m_Result = AC_RESULT_SUCCESS;
                    ac->m_ResultCountAC++;
                } else {
                    ac->m_Result = AC_RESULT_MISS;
                }
                return 0;
            }
            if (ac->m_AutoSuccessCount > 0) {
                ac->m_AutoSuccessCount--;
                ac->m_Result = AC_RESULT_SUCCESS;
                ac->m_ResultAC = 3;
                ac->m_Timer = 1001;
                continue;
            }
            {
                s32 hits = 0;
                ac->m_OutputParams[0] = 0;
                bool allDone = true;
                bool advance = true;
                for (s32 i = 0; i < ac->m_Params[2]; i++) {
                    u32 key = ac->m_ButtonDownKeys[i];
                    if (key == 0) {
                        continue;
                    }
                    if (ac->m_ButtonDownResults[i] != 0) {
                        hits++;
                        ac->m_OutputParams[0] = hits;
                        continue;
                    }
                    u32 trig = g_BtlPads[0].m_Trigger[0];
                    if (trig & key) {
                        ac->m_ButtonDownResults[i] = 1;
                        hits++;
                        ac->m_OutputParams[0] = hits;
                        if (ac->m_Params[1] == 1) {
                            allDone = i + 1 >= ac->m_Params[2];
                            break;
                        }
                    } else if (trig & 0xfff00) {
                        ac->m_ButtonDownResults[i] = -1;
                        ac->m_Result = AC_RESULT_MISS;
                        ac->m_Timer = 1001;
                        if (!(ac->m_Flag & 2) || hits < 1) {
                            ac->m_ResultAC = 4;
                            return 1;
                        }
                        ac->m_Result |= AC_RESULT_SUCCESS;
                        ac->m_ResultAC = 3;
                        advance = false;
                        allDone = false;
                        break;
                    } else {
                        allDone = false;
                        if (ac->m_Params[1] == 1) {
                            break;
                        }
                    }
                }
                if (static_cast<s32>(ac->m_ButtonDownIndex) != hits) {
                    ac->m_ButtonDownIndex = hits;
                }
                if (allDone) {
                    ac->m_Result = (ac->m_Result & ~3) | AC_RESULT_SUCCESS;
                    ac->m_ResultAC = (hits == 5 && ac->m_Params[3] == -3) ? 5 : 3;
                    ac->m_Timer = 1001;
                    continue;
                }
                ac->m_ButtonDownTimeLeft -= FrameStep();
                if (ac->m_ButtonDownTimeLeft >= 0.0f) {
                    if (advance) {
                        return 1;
                    }
                    continue;
                }
                ac->m_Result = AC_RESULT_MISS;
                ac->m_ResultAC = 2;
                ac->m_Timer = 1001;
                if (ac->m_Flag & 2) {
                    if (ac->m_Params[3] == -3) {
                        if (hits >= 1) {
                            ac->m_Result = AC_RESULT_SUCCESS;
                            ac->m_ResultAC = 4;
                            continue;
                        }
                    } else if (hits >= 1) {
                        ac->m_Result = AC_RESULT_SUCCESS;
                        ac->m_ResultAC = 3;
                        continue;
                    }
                } else {
                    if (ac->m_Params[3] == -4) {
                        ac->m_ResultAC = 2;
                    } else {
                        ac->m_ResultAC = 4;
                    }
                }
                continue;
            }
        case 1001:
            ac->m_Timer = 1002;
            continue;
        case 1002:
            ac->m_ButtonDownEndWait = 30.0f;
            ac->m_Timer = 1003;
            continue;
        case 1003:
            ac->m_ButtonDownEndWait -= FrameStep();
            if (ac->m_ButtonDownEndWait > 0.0f) {
                return 1;
            }
            {
                ui::UIButtonDown* disp = g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::BUTTON_DOWN_STATE_END;
                ac->m_Timer = 1004;
            }
            continue;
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
}

// The command's result (ACWork::m_Result).
// 0x7100474490
s32 ButtonDownResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the command; a unit playing it itself closes its display first.
// 0x71004744b0
void ButtonDownStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>()->isReady()) {
            ui::UIButtonDown* disp = g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::BUTTON_DOWN_STATE_END;
        }
    }
    ac->m_Timer = 1003;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
