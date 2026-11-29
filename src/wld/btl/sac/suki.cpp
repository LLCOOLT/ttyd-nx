// The Suki special move (unit ui/hud_3): the GameCube release's sac_suki.c.

#include <string.h>

#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UISuki* Manager::getUI<UISuki>() {
    return DynamicCast<UISuki>(m_UIs[UI_INDEX_SUKI].get());
}

}  // namespace ui

namespace sac {

// 0x71004d6e70
s32 MainSuki(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // TODO: the clearing of the work (0x3aa0 to 0x3e00, and 0x408c; 0x289 bytes from 0x3e00).
        ac->m_SukiArg = arg;
        ac->m_ResultAC = 0;
        // The star stone's attack points and the images they show.
        ac->m_SukiAttackPoints[0] = math::Vec3(95.0f, 35.0f, -150.0f);
        ac->m_SukiAttackPoints[1] = math::Vec3(180.0f, 80.0f, -150.0f);
        ac->m_SukiAttackPoints[2] = math::Vec3(95.0f, 110.0f, -150.0f);
        ac->m_SukiAttackPoints[3] = math::Vec3(10.0f, 80.0f, -150.0f);
        ac->m_SukiAttackPoints[4] = math::Vec3(30.0f, -10.0f, -150.0f);
        ac->m_SukiAttackPoints[5] = math::Vec3(160.0f, -10.0f, -150.0f);
        for (s32 i = 0; i < SAC_SUKI_ATTACK_POINT_MAX; i++) {
            strcpy(ac->m_SukiImageNames[i], "sac_suki_img0");
            ac->m_SukiImageNames[i][12] = static_cast<char>('0' + i);
        }
        // TODO: the cursor at (0, -1000) (0x3b80).
    }
    switch (ac->m_SukiStep) {
    case 1:
        ac->m_SukiStep = 2;
        // TODO: opens the display (UISuki: its base layout at 0x1f0 shown, states at 0x500 and
        // 0x508) and sets the first-round flag (0x4088).
        // fall through
    case 2:
        // TODO: the rounds of buttons (0x71004d7124 to 0x71004d85fc): each round copies its
        // buttons (0x3b90, 0xe0 bytes) to 0x3c70 and reads its parameters; m_SukiResult counts
        // the rounds cleared.
        break;
    default:
        break;
    }
    return 0;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
