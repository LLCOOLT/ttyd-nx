// The battle unit data file enemy/gullible_clauda (Flurrie on the side of the fake Mario): fixed data for
// the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gullible_clauda_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_clauda"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_clauda"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gullible_clauda("ENEMY_GULLIBLE_CLAUDA_BASIC_PARAM", UNITATTR_Noncombatant,
                                       "ENEMY_GULLIBLE_CLAUDA_REGIST_STATUS", 1, "gullibleClauda_parts",
                                       "gullibleClauda_init_event", gullible_clauda_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
