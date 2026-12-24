// The battle unit data file enemy/boomerang_bros (Boomerang Bro): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA boomerang_bros_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_boomerang_bros("ENEMY_BOOMERANG_BROS_BASIC_PARAM", UNITATTR_NULL,
                                      "ENEMY_BOOMERANG_BROS_REGIST_STATUS", 4, "boomerangBros_parts",
                                      "boomerangBros_init_event", boomerang_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
