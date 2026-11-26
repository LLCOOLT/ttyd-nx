// The battle unit data file boss/cortez_rapier: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA cortez_rapier_data_table[] = {
    {11, "cortez_damage_sub_event"},
    {52, "cortez_weapon_dead_event"},
    {79, "cortez_weapon_break_event"},
    {61, "cortez_weapon_blow_dead_event"},
    {12, "cortez_weapon_blow_damage_event"},
    {38, "cortez_weapon_counter_damage_event"},
    {26, "cortez_weapon_counter_damage_event"},
    {27, "cortez_weapon_counter_damage_event"},
    {28, "cortez_weapon_counter_damage_event"},
    {29, "cortez_weapon_counter_damage_event"},
    {30, "cortez_weapon_counter_damage_event"},
    {31, "cortez_weapon_counter_damage_event"},
    {32, "cortez_weapon_counter_damage_event"},
    {33, "cortez_weapon_counter_damage_event"},
    {34, "cortez_weapon_counter_damage_event"},
    {35, "cortez_weapon_counter_damage_event"},
    {36, "cortez_weapon_counter_damage_event"},
    {37, "cortez_weapon_counter_damage_event"},
    {41, "avoid_thorn_event"},
    {39, "avoid_thorn_event"},
    {40, "avoid_thorn_event"},
    {0, 0},
};

data::UNITFIXDATA unit_cortez_rapier("ENEMY_CORTEZ_RAPIER_BASIC_PARAM", 0x2000004, "ENEMY_CORTEZ_RAPIER_REGIST_STATUS",
                                     1, "bossCortezRapier_parts", "bossCortezRapier_init_event",
                                     cortez_rapier_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
