// The battle unit data file boss/batten_satellite: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA batten_satellite_data_table[] = {
    {26, "dmg_counter_event"},
    {27, "dmg_counter_event"},
    {28, "dmg_counter_event"},
    {29, "dmg_counter_event"},
    {30, "dmg_counter_event"},
    {31, "dmg_counter_event"},
    {32, "dmg_counter_event"},
    {33, "dmg_counter_event"},
    {34, "dmg_counter_event"},
    {35, "dmg_counter_event"},
    {36, "dmg_counter_event"},
    {37, "dmg_counter_event"},
    {38, "dmg_counter_event"},
    {53, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_batten_satellite("ENEMY_BATTEN_SATELLITE_BASIC_PARAM", 0x4,
                                        "ENEMY_BATTEN_SATELLITE_REGIST_STATUS", 1, "bossBattenSatellite_parts",
                                        "bossBattenSatellite_init_event", batten_satellite_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
