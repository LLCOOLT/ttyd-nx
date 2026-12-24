// The battle unit data file enemy/gullible_christine (Goombella on the side of the fake Mario): fixed data
// for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gullible_christine_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_christine"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_christine"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gullible_christine("ENEMY_GULLIBLE_CHRISTINE_BASIC_PARAM", UNITATTR_Noncombatant,
                                          "ENEMY_GULLIBLE_CHRISTINE_REGIST_STATUS", 1, "gullibleChristine_parts",
                                          "gullibleChristine_init_event", gullible_christine_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
