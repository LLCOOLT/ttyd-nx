// The aimed shot action command (unit ui/hud_3, entry 14 of the action command table at
// 0x7100ecefe0).

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui_shot_target.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIShotTarget* Manager::getUI<UIShotTarget>() {
    return DynamicCast<UIShotTarget>(m_UIs[UI_INDEX_SHOT_TARGET].get());
}

}  // namespace ui

namespace ac {

// The action command's result (ACWork::m_Result).
s32 ShotTargetResult() {
    return g_BattleWork->m_AC->m_Result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the stopping one.
void ShotTargetStop() {
    g_BattleWork->m_AC->m_Timer = 1003;
}

}  // namespace ac

}  // namespace btl
}  // namespace wld
