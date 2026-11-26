// The battle unit data file boss/zonbaba: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA zonbaba_data_table[] = {
    {11, "zonbaba_damage_sub_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {9, "bossZonbaba_attack_declare_event"},
    {73, "battle_pre_entry_event"},
    {0, 0},
};

data::UNITFIXDATA unit_zonbaba("ENEMY_ZONBABA_BASIC_PARAM", 0x200000, "ENEMY_ZONBABA_REGIST_STATUS", 2,
                               "bossZonbaba_parts", "bossZonbaba_init_event", zonbaba_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
