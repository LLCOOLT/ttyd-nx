// The buttons-in-order action command (entry 9 of the action command table).

#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_button_down.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIButtonDown* Manager::getUI<UIButtonDown>() {
    return DynamicCast<UIButtonDown>(m_UIs[UI_INDEX_BUTTON_DOWN].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Step from AC_STEP_START on. Names invented.
const s32 BUTTON_DOWN_STEP_PRESS = 1000;  // the buttons are pressed
const s32 BUTTON_DOWN_STEP_DONE = 1001;
const s32 BUTTON_DOWN_STEP_WAIT_STOP = 1002;  // waits for ButtonDownStop
const s32 BUTTON_DOWN_STEP_STOP = 1003;  // keeps the display up for a while
const s32 BUTTON_DOWN_STEP_CLOSE_WAIT = 1004;  // then closes it
const s32 BUTTON_DOWN_STEP_CLOSED = 1005;

// Any button, trigger or direction of the stick.
const u32 ANY_KEY = 0xfff00;

// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

/**
 * The keys the game can ask for. The last is one bit of each trigger: 0x4000 of BTLPAD_TRIGGERLEFT and 0x8000
 * of BTLPAD_TRIGGERRIGHT.
 */
const u32 s_ButtonDownKeys[7] = {
    BTLPAD_A,
    BTLPAD_B,
    BTLPAD_X,
    BTLPAD_Y,
    BTLPAD_TRIGGERLEFT,
    BTLPAD_TRIGGERRIGHT,
    0xc000,
};

inline f32 FrameStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

}  // namespace

/**
 * Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself, 1 otherwise.
 *
 * The parameters (ACWork::m_Params):
 * [0] the frames the command lasts
 * [1] ACBTDWNTYPE_*: whether the buttons are pressed in order
 * [2] how many buttons there are
 * [3] ACBUTTONTYPE_RANDOM_*: which buttons can come
 */
s32 ButtonDownMain() {
    ACWork* ac = g_BattleWork->m_AC;
    for (;;) {
        // Set when a wrong button ends the command: its next step runs in this same frame.
        bool again = false;
        switch (ac->m_Step) {
        case AC_STEP_START:
            ac->m_Step = BUTTON_DOWN_STEP_PRESS;
            ac->m_ButtonDownIndex = 0;
            ac->m_ButtonDownTimeLeft = static_cast<f32>(ac->m_Params[0]);
            // fallthrough
        case BUTTON_DOWN_STEP_PRESS:
            if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
                if (ac->m_Flags & ACPROPERTY_CONFUSE_ACT_WAIT) {
                    ac->m_Delay -= FrameStep();
                    if (ac->m_Delay >= 0.0f) {
                        break;
                    }
                }
                if (Irand(100) < AUTO_SUCCESS_RATE) {
                    ac->m_Result = ACSTATUS_SUCCESS;
                    ac->m_ResultCountAC++;
                    return 0;
                }
                ac->m_Result = ACSTATUS_FAILED;
                return 0;
            }
            if (ac->m_AutoSuccessCount > 0) {
                ac->m_AutoSuccessCount--;
                ac->m_Result = ACSTATUS_SUCCESS;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_Step = BUTTON_DOWN_STEP_DONE;
                continue;
            }
            {
                ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] = 0;
                bool allDone = true;
                for (s32 i = 0; i < ac->m_Params[2]; i++) {
                    u32 key = ac->m_ButtonDownKeys[i];
                    if (key == 0) {
                        continue;
                    }
                    if (ac->m_ButtonDownResults[i] != 0) {
                        ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON]++;
                        continue;
                    }
                    u32 trig = g_BtlPads[0].m_Trigger[0];
                    if (trig & key) {
                        ac->m_ButtonDownResults[i] = 1;
                        ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON]++;
                        if (ac->m_Params[1] == ACBTDWNTYPE_BUTTON_SEQUENCE) {
                            if (i + 1 < ac->m_Params[2]) {
                                allDone = false;
                            }
                            break;
                        }
                    } else if (trig & ANY_KEY) {
                        ac->m_ButtonDownResults[i] = -1;
                        ac->m_Result = ACSTATUS_FAILED;
                        ac->m_Step = BUTTON_DOWN_STEP_DONE;
                        if (ac->m_Flag & ACFLAG_BUTTONDOWN_SUCCESS_LINE_1) {
                            if (ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] >= 1) {
                                ac->m_Result |= ACSTATUS_SUCCESS;
                                ac->m_ResultAC = ACRESULT_SUCCESS;
                                ac->m_Step = BUTTON_DOWN_STEP_DONE;
                                again = true;
                                break;
                            }
                            ac->m_ResultAC = ACRESULT_MISS;
                            return 1;
                        }
                        ac->m_ResultAC = ACRESULT_MISS;
                        return 1;
                    } else {
                        allDone = false;
                        if (ac->m_Params[1] == ACBTDWNTYPE_BUTTON_SEQUENCE) {
                            break;
                        }
                    }
                }
                if (static_cast<s32>(ac->m_ButtonDownIndex) !=
                    ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON]) {
                    ac->m_ButtonDownIndex = ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON];
                }
                if (allDone) {
                    ac->m_Result = (ac->m_Result & ~(ACSTATUS_WAIT | ACSTATUS_SUCCESS)) | ACSTATUS_SUCCESS;
                    ac->m_ResultAC = (ac->m_Params[3] == ACBUTTONTYPE_RANDOM_ABXY &&
                                      ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] == 5)
                                         ? ACRESULT_PERFECT
                                         : ACRESULT_SUCCESS;
                    ac->m_Step = BUTTON_DOWN_STEP_DONE;
                    continue;
                }
                ac->m_ButtonDownTimeLeft -= FrameStep();
                if (ac->m_ButtonDownTimeLeft >= 0.0f) {
                    break;
                }
                ac->m_Result = ACSTATUS_FAILED;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
                ac->m_Step = BUTTON_DOWN_STEP_DONE;
                if (ac->m_Flag & ACFLAG_BUTTONDOWN_SUCCESS_LINE_1) {
                    if (ac->m_Params[3] == ACBUTTONTYPE_RANDOM_ABXY) {
                        ac->m_Result = ACSTATUS_SUCCESS;
                        if (ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] >= 1) {
                            ac->m_ResultAC = ACRESULT_SUCCESS;
                            ac->m_Step = BUTTON_DOWN_STEP_DONE;
                            continue;
                        }
                        ac->m_ResultAC = ACRESULT_MISS;
                        ac->m_Step = BUTTON_DOWN_STEP_DONE;
                        continue;
                    } else if (ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] >= 1) {
                        ac->m_Result = ACSTATUS_SUCCESS;
                        ac->m_ResultAC = ACRESULT_MISS;
                        ac->m_Step = BUTTON_DOWN_STEP_DONE;
                    }
                } else {
                    if (ac->m_Params[3] == ACBUTTONTYPE_RANDOM_BX) {
                        ac->m_ResultAC = ACRESULT_FAILED_LATE;
                    } else {
                        ac->m_ResultAC = ACRESULT_MISS;
                    }
                }
                continue;
            }
        case BUTTON_DOWN_STEP_DONE:
            ac->m_Step = BUTTON_DOWN_STEP_WAIT_STOP;
            break;
        case BUTTON_DOWN_STEP_WAIT_STOP:
            break;
        case BUTTON_DOWN_STEP_STOP:
            ac->m_ButtonDownEndWait = 30.0f;
            ac->m_Step = BUTTON_DOWN_STEP_CLOSE_WAIT;
            break;
        case BUTTON_DOWN_STEP_CLOSE_WAIT:
            ac->m_ButtonDownEndWait -= FrameStep();
            if (ac->m_ButtonDownEndWait <= 0.0f) {
                ui::UIButtonDown* disp = g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>();
                disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
                disp->m_State = ui::BUTTON_DOWN_STATE_END;
                ac->m_Step = BUTTON_DOWN_STEP_CLOSED;
            }
            break;
        case BUTTON_DOWN_STEP_CLOSED:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_DispFunc = nullptr;
            ac->m_StopFunc = nullptr;
            break;
        case AC_STEP_INIT: {
            ac->m_ResultAC = ACRESULT_NONE;
            ac->m_Result = ACSTATUS_WAIT;
            ac->m_OutputParams[ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON] = 0;
            g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>()->start();
            for (s32 i = 0; i < 13; i++) {
                ac->m_ButtonDownKeys[i] = 0;
                ac->m_ButtonDownResults[i] = 0;
            }
            u32 prevKey = 1;
            s32 streak = 0;
            for (s32 i = 0; i < ac->m_Params[2]; i++) {
                u32 key = 0;
                switch (ac->m_Params[3]) {
                case ACBUTTONTYPE_RANDOM_AB: {
                    key = Irand(100) < streak * 20 + 50 ? BTLPAD_A : BTLPAD_B;
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    if (key == prevKey) {
                        if (prevKey == BTLPAD_A) {
                            streak--;
                            continue;
                        }
                        streak++;
                        continue;
                    }
                    streak = 0;
                    prevKey = key;
                    break;
                }
                case ACBUTTONTYPE_RANDOM_ABXY:
                    if (ac->m_Flag & ACFLAG_BUTTONDOWN_ABXY_SETREPEAT_ENABLE) {
                        key = s_ButtonDownKeys[Irand(4)];
                        ac->m_ButtonDownKeys[i] = key;
                        ac->m_ButtonDownResults[i] = 0;
                        if (key == prevKey) {
                            streak++;
                        } else {
                            streak = 0;
                        }
                        if (streak >= 4) {
                            streak = 0;
                            while (key == prevKey) {
                                key = s_ButtonDownKeys[Irand(4)];
                                ac->m_ButtonDownKeys[i] = key;
                            }
                        }
                        prevKey = key;
                    } else {
                        bool unique;
                        do {
                            key = s_ButtonDownKeys[Irand(4)];
                            unique = true;
                            for (s32 j = i - 1; j >= 0; j--) {
                                if (ac->m_ButtonDownKeys[j] == key) {
                                    unique = false;
                                }
                            }
                        } while (!unique);
                        ac->m_ButtonDownKeys[i] = key;
                        ac->m_ButtonDownResults[i] = 0;
                    }
                    break;
                case ACBUTTONTYPE_RANDOM_BX: {
                    key = Irand(100) < streak * 40 + 50 ? BTLPAD_B : BTLPAD_X;
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    if (key == prevKey) {
                        if (prevKey == BTLPAD_B) {
                            streak--;
                            continue;
                        }
                        streak++;
                        continue;
                    }
                    streak = 0;
                    prevKey = key;
                    break;
                }
                default: {
                    bool unique;
                    do {
                        key = s_ButtonDownKeys[Irand(7)];
                        unique = true;
                        for (s32 j = i - 1; j >= 0; j--) {
                            if (ac->m_ButtonDownKeys[j] == key) {
                                unique = false;
                            }
                        }
                    } while (!unique);
                    ac->m_ButtonDownKeys[i] = key;
                    ac->m_ButtonDownResults[i] = 0;
                    break;
                }
                }
            }
            ac->m_Step = AC_STEP_READY;
            break;
        }
        }
        if (again) {
            continue;
        }
        return 1;
    }
}

/** The command's result (ACWork::m_Result). */
s32 ButtonDownResult() {
    return g_BattleWork->m_AC->m_Result;
}

/** Stops the command; a unit playing it itself closes its display first. */
void ButtonDownStop() {
    ACWork* ac = g_BattleWork->m_AC;
    if ((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        if (g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>()->isReady()) {
            ui::UIButtonDown* disp = g_BattleWork->m_UIManager->getUI<ui::UIButtonDown>();
            disp->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
            disp->m_State = ui::BUTTON_DOWN_STATE_END;
        }
    }
    ac->m_Step = BUTTON_DOWN_STEP_STOP;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
