// The held power gauge action command (unit ui/hud, entry 10 of the action command table at
// 0x7100ecefe0).

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_power_gauge.h"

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

// Runs a frame of the command: 0 once the result is drawn for a unit that plays it itself,
// 1 otherwise.
// 0x7100474b40
s32 PowerGaugeMain() {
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
