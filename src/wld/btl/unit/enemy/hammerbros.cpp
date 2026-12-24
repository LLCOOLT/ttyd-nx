// The battle unit data file enemy/hammerbros (Hammer Bro): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hammer_bros_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hammer_bros("ENEMY_HAMMER_BROS_BASIC_PARAM", UNITATTR_NULL, "ENEMY_HAMMER_BROS_REGIST_STATUS",
                                   6, "hammerbros_parts", "hammerbros_init_event", hammer_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
