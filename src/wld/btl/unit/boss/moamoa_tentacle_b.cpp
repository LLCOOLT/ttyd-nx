// The battle unit data file boss/moamoa_tentacle_b: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA moamoa_tentacle_b_data_table[] = {
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_moamoa_tentacle_b("ENEMY_MOAMOA_TENTACLE_B_BASIC_PARAM", 0x200000,
                                         "ENEMY_MOAMOA_TENTACLE_B_REGIST_STATUS", 1, "bossMoamoaTentacleB_parts",
                                         "bossMoamoaTentacleB_init_event", moamoa_tentacle_b_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
