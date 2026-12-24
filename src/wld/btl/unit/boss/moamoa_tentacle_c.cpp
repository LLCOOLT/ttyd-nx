// The battle unit data file boss/moamoa_tentacle_c (the Smorg's tentacle C): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA moamoa_tentacle_c_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_moamoa_tentacle_c("ENEMY_MOAMOA_TENTACLE_C_BASIC_PARAM", UNITATTR_NoSpin,
                                         "ENEMY_MOAMOA_TENTACLE_C_REGIST_STATUS", 1, "bossMoamoaTentacleC_parts",
                                         "bossMoamoaTentacleC_init_event", moamoa_tentacle_c_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
