// The battle unit data file enemy/barriern_custom_satellite: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA barriern_custom_satellite_data_table[] = {
    {51, "predead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_barriern_custom_satellite("ENEMY_BARRIERN_CUSTOM_SATELLITE_BASIC_PARAM", 0x4,
                                                 "ENEMY_BARRIERN_CUSTOM_SATELLITE_REGIST_STATUS", 4,
                                                 "barriernCustomSatellite_parts", "barriernCustomSatellite_init_event",
                                                 barriern_custom_satellite_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
