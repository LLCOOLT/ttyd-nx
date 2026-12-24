// The battle unit data file enemy/teresa (Boo): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA teresa_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_teresa("ENEMY_TERESA_BASIC_PARAM", UNITATTR_Fly, "ENEMY_TERESA_REGIST_STATUS", 1,
                              "btl_teresa_parts", "btl_teresa_init_event", teresa_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
