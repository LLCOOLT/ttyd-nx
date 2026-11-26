// The battle unit data file enemy/togemet: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA togemet_data_table[] = {
    {62, "btldefaultevt_Reaction_Met"},
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA togemet_data_table_ceil[] = {
    {62, "btldefaultevt_Reaction_Met_Ceil"},
    {28, "counter_damage_event_ceil"},
    {27, "counter_damage_event_ceil"},
    {29, "counter_damage_event_ceil"},
    {30, "counter_damage_event_ceil"},
    {31, "counter_damage_event_ceil"},
    {32, "counter_damage_event_ceil"},
    {33, "counter_damage_event_ceil"},
    {34, "counter_damage_event_ceil"},
    {35, "counter_damage_event_ceil"},
    {36, "counter_damage_event_ceil"},
    {37, "counter_damage_event_ceil"},
    {38, "counter_damage_event_ceil"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_togemet("ENEMY_TOGEMET_BASIC_PARAM", 0, "ENEMY_TOGEMET_REGIST_STATUS", 1, "btl_togemet_parts",
                               "btl_togemet_init_event", togemet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
