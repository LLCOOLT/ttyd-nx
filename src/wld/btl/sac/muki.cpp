// The Muki (Power Lift) special move (unit ui/hud_3): the GameCube release's sac_muki.c.

#include "wld/btl/ui/ui_muki.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIMuki* Manager::getUI<UIMuki>() {
    return DynamicCast<UIMuki>(m_UIs[UI_INDEX_MUKI].get());
}

}  // namespace ui

namespace sac {

// 0x71004d0890
s32 MainMuki(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // TODO: the clearing of the work (0x2e90 to 0x3888: its model handles at 0x3530 and
        // 0x35d0 cleared, 0x2a0 bytes from 0x35e8).
        ac->m_MukiArg = arg;
        ac->m_ResultAC = 0;
    }
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->getBodyParts();
    (void)body;
    // TODO: the rest of the step (0x71004d0b70 to 0x71004d35f4): the GameCube release's
    // main_base, main_cursor, main_point, main_icon and main_star; m_MukiPow and m_MukiDef are
    // its results.
    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
