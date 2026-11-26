// The second timing gauge action command (unit ui/hud_3, entry 6 of the action command table at
// 0x7100ecefe0).

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui_gauge_timing2.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIGaugeTiming2* Manager::getUI<UIGaugeTiming2>() {
    return DynamicCast<UIGaugeTiming2>(m_UIs[UI_INDEX_GAUGE_TIMING2].get());
}

}  // namespace ui

namespace ac {

// The action command's result (ACWork::m_Result).
s32 GaugeTiming2Result() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one unless bit 0 of
// its display flags is set.
void GaugeTiming2Stop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_DispFlags & 1)) {
        ac->m_Timer = 1003;
    }
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
