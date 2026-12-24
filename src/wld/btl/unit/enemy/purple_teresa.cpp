// The battle unit data file enemy/purple_teresa (Dark Boo): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA purple_teresa_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_purple_teresa("ENEMY_PURPLE_TERESA_BASIC_PARAM", UNITATTR_Fly,
                                     "ENEMY_PURPLE_TERESA_REGIST_STATUS", 1, "purpleTeresa_parts",
                                     "purpleTeresa_init_event", purple_teresa_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
