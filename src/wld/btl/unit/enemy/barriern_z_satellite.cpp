// The battle unit data file enemy/barriern_z_satellite (Mini-Z-Yux): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA barriern_satellite_z_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_barriern_satellite_z("ENEMY_BARRIERN_SATELLITE_Z_BASIC_PARAM", UNITATTR_Fly,
                                            "ENEMY_BARRIERN_SATELLITE_Z_REGIST_STATUS", 4, "barriernZSatellite_parts",
                                            "barriernZSatellite_init_event", barriern_satellite_z_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
