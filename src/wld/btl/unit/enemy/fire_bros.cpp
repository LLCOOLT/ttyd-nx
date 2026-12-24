// The battle unit data file enemy/fire_bros (Fire Bro): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA fire_bros_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_fire_bros("ENEMY_FIRE_BROS_BASIC_PARAM", UNITATTR_NULL, "ENEMY_FIRE_BROS_REGIST_STATUS", 7,
                                 "fireBros_parts", "fireBros_init_event", fire_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
