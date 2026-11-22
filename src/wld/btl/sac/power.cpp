// The special moves' damage functions (unit ui/hud_3), which their weapons name.

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace weapon {

// The power of the Deka (Power Lift) game's result.
s32 weaponGetPower_Deka(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts) {
    return g_BattleWork->m_AC->m_DekaResult + 1;
}

// The damage the scissor game gave the enemy `target`, 0 for any other unit.
s32 weaponGetPower_Scissor(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                           unit::UNITPARTS* parts) {
    if (target == nullptr || target->m_Belong != unit::BTL_BELONG_MONSTER) {
        return 0;
    }
    ACWork* ac = g_BattleWork->m_AC;
    for (s32 i = 0; i < SAC_SCISSOR_UNIT_MAX; i++) {
        if (target->m_Id == ac->m_ScissorUnitIds[i]) {
            return ac->m_ScissorDamages[i];
        }
    }
    return 0;
}

// The weapon's power for the number of action commands the zubastar game counted.
s32 weaponGetPower_ZubaStar(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                            unit::UNITPARTS* parts) {
    return weapon->m_RawPower[g_BattleWork->m_AC->m_ZubaStarACCount];
}

}  // namespace weapon
}  // namespace btl
}  // namespace wld
