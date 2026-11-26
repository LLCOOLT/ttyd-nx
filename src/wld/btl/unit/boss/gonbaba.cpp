// The battle unit data file boss/gonbaba: fixed data for the battle data module, and the power of
// its weapons.

#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA gonbaba_data_table[] = {
    {11, "gonbaba_damage_sub_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {9, "bossGonbaba_attack_declare_event"},
    {73, "battle_pre_entry_event"},
    {0, 0},
};

data::UNITFIXDATA unit_gonbaba("ENEMY_GONBABA_BASIC_PARAM", 0x200000, "ENEMY_GONBABA_REGIST_STATUS", 3,
                               "bossGonbaba_parts", "bossGonbaba_init_event", gonbaba_data_table);

}  // namespace boss
}  // namespace unit

namespace weapon {

// The weapon's power less the attacker's unit work 0, at least 1.
s32 weaponGetPower_Gonbaba(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts) {
    s32 power = weapon->m_RawPower[0] - attacker->m_UnitWork[0].getInt();
    return power > 1 ? power : 1;
}

}  // namespace weapon
}  // namespace btl
}  // namespace wld
