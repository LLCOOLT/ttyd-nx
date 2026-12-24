// The battle unit data file enemy/badge_borodo (Badge Bandit): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA badge_borodo_data_table[] = {
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "borodo_blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_badge_borodo("ENEMY_BADGE_BORODO_BASIC_PARAM", UNITATTR_NULL,
                                    "ENEMY_BADGE_BORODO_REGIST_STATUS", 1, "badgeBorodo_parts",
                                    "badgeBorodo_init_event", badge_borodo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
