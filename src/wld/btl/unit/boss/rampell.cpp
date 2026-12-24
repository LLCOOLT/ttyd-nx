// The battle unit data file boss/rampell (Doopliss in chapter 4, the first fight): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** Mario's double's events by index. */
data::BATTLEDATA bossRampell_data_table_fmario[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_fmario"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_fmario"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_rampell by index. */
data::BATTLEDATA rampell_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_rampell("ENEMY_RAMPELL_BASIC_PARAM", UNITATTR_NULL, "ENEMY_RAMPELL_REGIST_STATUS", 1,
                               "bossRampell_parts", "bossRampell_init_event", rampell_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
