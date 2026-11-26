// The wide timing action command (unit ui/hud_3, entry 1 of the action command table at
// 0x7100ecefe0).

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"

namespace wld {
namespace btl {
namespace ac {

// The action command's result (ACWork::m_Result).
s32 TimingWideResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void TimingWideStop() {
    g_BattleWork->m_AC->m_Timer = 1004;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
