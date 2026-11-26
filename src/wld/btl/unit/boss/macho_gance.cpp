// The battle unit data file boss/macho_gance: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA macho_gance_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {52, "dead_event"},
    {38, "macho_gance_counter_damage_event"},
    {26, "macho_gance_counter_damage_event"},
    {27, "macho_gance_counter_damage_event"},
    {28, "macho_gance_counter_damage_event"},
    {29, "macho_gance_counter_damage_event"},
    {30, "macho_gance_counter_damage_event"},
    {31, "macho_gance_counter_damage_event"},
    {32, "macho_gance_counter_damage_event"},
    {33, "macho_gance_counter_damage_event"},
    {34, "macho_gance_counter_damage_event"},
    {35, "macho_gance_counter_damage_event"},
    {36, "macho_gance_counter_damage_event"},
    {37, "macho_gance_counter_damage_event"},
    {0, 0},
};

data::UNITFIXDATA unit_macho_gance("ENEMY_MACHO_GANCE_BASIC_PARAM", 0, "ENEMY_MACHO_GANCE_REGIST_STATUS", 1,
                                   "bossMachoGance_parts", "bossMachoGance_init_event", macho_gance_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
