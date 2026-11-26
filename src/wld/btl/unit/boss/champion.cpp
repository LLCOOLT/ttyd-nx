// The battle unit data file boss/champion: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA champion_data_table[] = {
    {62, "btldefaultevt_Reaction_Chanmpion"},
    {29, "counter_damage_event"},
    {30, "counter_damage_event"},
    {31, "counter_damage_event"},
    {32, "counter_damage_event"},
    {33, "counter_damage_event"},
    {34, "counter_damage_event"},
    {35, "counter_damage_event"},
    {36, "counter_damage_event"},
    {37, "counter_damage_event"},
    {38, "counter_damage_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_champion("ENEMY_CHAMPION_BASIC_PARAM", 0, "ENEMY_CHAMPION_REGIST_STATUS", 1,
                                "bossChampion_parts", "bossChampion_init_event", champion_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
