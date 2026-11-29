// The mashed-button action command (unit ui/hud, entry 3 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_repeat_dly.h"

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

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x710046d910
s32 RepeatDlyMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
    case 1000:
        if ((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Flags & AC_FLAG_DELAY) {
                ac->m_Delay -= pouch::g_PouchData->fieldTimeStep;
                if (ac->m_Delay >= 0.0f) {
                    return 1;
                }
            }
            // TODO: the random result (as in KeepLeftMain).
            return 0;
        }
        // TODO: the input steps;.
        return 1;
    default:
        // TODO: the setup (step 0), the start (100) and the closing steps (1001 and up).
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
