// The battle unit data file enemy/gullible_nokotarou (Koops on the side of the fake Mario): fixed data for
// the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gullible_nokotarou_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_nokotarou"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_nokotarou"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gullible_nokotarou("ENEMY_GULLIBLE_NOKOTAROU_BASIC_PARAM", UNITATTR_Noncombatant,
                                          "ENEMY_GULLIBLE_NOKOTAROU_REGIST_STATUS", 1, "gullibleNokotarou_parts",
                                          "gullibleNokotarou_init_event", gullible_nokotarou_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
