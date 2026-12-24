// The battle unit data file enemy/gullible_yoshi (Yoshi on the side of the fake Mario): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gullible_yoshi_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_yoshi"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_yoshi"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gullible_yoshi("ENEMY_GULLIBLE_YOSHI_BASIC_PARAM", UNITATTR_Noncombatant,
                                      "ENEMY_GULLIBLE_YOSHI_REGIST_STATUS", 1, "gullibleYoshi_parts",
                                      "gullibleYoshi_init_event", gullible_yoshi_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
