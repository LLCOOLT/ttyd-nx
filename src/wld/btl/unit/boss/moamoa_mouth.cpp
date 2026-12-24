// The battle unit data file boss/moamoa_mouth (the Smorg's claw): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA moamoa_mouth_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_moamoa_mouth("ENEMY_MOAMOA_MOUTH_BASIC_PARAM", UNITATTR_Leader | UNITATTR_NoSpin,
                                    "ENEMY_MOAMOA_MOUTH_REGIST_STATUS", 1, "bossMoamoaMouth_parts",
                                    "bossMoamoaMouth_init_event", moamoa_mouth_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
