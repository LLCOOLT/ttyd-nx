// Tattle's aiming action command (unit ui/hud_3, entry 15 of the action command table at
// 0x7100ecefe0).

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui_monosiri_target.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIMonosiriTarget* Manager::getUI<UIMonosiriTarget>() {
    return DynamicCast<UIMonosiriTarget>(m_UIs[UI_INDEX_MONOSIRI_TARGET].get());
}

}  // namespace ui

namespace ac {

// The action command's result (ACWork::m_Result).
s32 MonosiriTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void MonosiriTargetStop() {
    g_BattleWork->m_AC->m_Timer = 1002;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
