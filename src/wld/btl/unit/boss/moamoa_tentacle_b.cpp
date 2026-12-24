// The battle unit data file boss/moamoa_tentacle_b (the Smorg's tentacle B): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA moamoa_tentacle_b_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_moamoa_tentacle_b("ENEMY_MOAMOA_TENTACLE_B_BASIC_PARAM", UNITATTR_NoSpin,
                                         "ENEMY_MOAMOA_TENTACLE_B_REGIST_STATUS", 1, "bossMoamoaTentacleB_parts",
                                         "bossMoamoaTentacleB_init_event", moamoa_tentacle_b_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
