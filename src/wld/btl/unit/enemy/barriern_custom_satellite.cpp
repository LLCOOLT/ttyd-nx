// The battle unit data file enemy/barriern_custom_satellite (Mini-X-Yux): fixed data for the battle data
// module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA barriern_custom_satellite_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_barriern_custom_satellite("ENEMY_BARRIERN_CUSTOM_SATELLITE_BASIC_PARAM", UNITATTR_Fly,
                                                 "ENEMY_BARRIERN_CUSTOM_SATELLITE_REGIST_STATUS", 4,
                                                 "barriernCustomSatellite_parts",
                                                 "barriernCustomSatellite_init_event",
                                                 barriern_custom_satellite_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
