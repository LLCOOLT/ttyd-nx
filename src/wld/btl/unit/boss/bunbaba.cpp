// The battle unit data file boss/bunbaba: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA bunbaba_data_table[] = {
    {11, "bunbaba_damage_sub_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {9, "bossBunbaba_attack_declare_event"},
    {73, "battle_pre_entry_event"},
    {8, "bunbaba_recovery_event"},
    {0, 0},
};

data::UNITFIXDATA unit_bunbaba("ENEMY_BUNBABA_BASIC_PARAM", 0x200000, "ENEMY_BUNBABA_REGIST_STATUS", 2,
                               "bossBunbaba_parts", "bossBunbaba_init_event", bunbaba_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
