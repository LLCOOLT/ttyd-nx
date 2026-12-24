// The battle unit data file boss/gonbaba (Hooktail): fixed data for the battle data module, and the power of her
// weapons.

#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA gonbaba_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "gonbaba_damage_sub_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "bossGonbaba_attack_declare_event"},
    {BATTLEDATAINDEX_EVT_PRE_ENTRY, "battle_pre_entry_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gonbaba("ENEMY_GONBABA_BASIC_PARAM", UNITATTR_NoSpin, "ENEMY_GONBABA_REGIST_STATUS", 3,
                               "bossGonbaba_parts", "bossGonbaba_init_event", gonbaba_data_table);

}  // namespace boss
}  // namespace unit

namespace weapon {

/** The weapon's power, less by what her scripts keep in unit work 0; at least 1. */
s32 weaponGetPower_Gonbaba(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts) {
    s32 power = weapon->m_RawPower[0] - attacker->m_UnitWork[0].getInt();
    return power > 1 ? power : 1;
}

}  // namespace weapon
}  // namespace btl
}  // namespace wld
