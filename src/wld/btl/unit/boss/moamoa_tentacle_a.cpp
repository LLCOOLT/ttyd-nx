// The battle unit data file boss/moamoa_tentacle_a: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA moamoa_tentacle_a_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_moamoa_tentacle_a("ENEMY_MOAMOA_TENTACLE_A_BASIC_PARAM", 0x200000,
                                         "ENEMY_MOAMOA_TENTACLE_A_REGIST_STATUS", 1, "bossMoamoaTentacleA_parts",
                                         "bossMoamoaTentacleA_init_event", moamoa_tentacle_a_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
