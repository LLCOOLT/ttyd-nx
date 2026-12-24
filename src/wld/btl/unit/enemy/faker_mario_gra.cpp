// The battle unit data file enemy/faker_mario_gra (Doopliss as Mario, invincible, in chapter 4): fixed
// data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA faker_mario_gra_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_fmario"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_faker_mario_gra("ENEMY_FAKER_MARIO_GRA_BASIC_PARAM", UNITATTR_NULL,
                                       "ENEMY_FAKER_MARIO_GRA_REGIST_STATUS", 1, "fakerMarioGra_parts",
                                       "fakerMarioGra_init_event", faker_mario_gra_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
