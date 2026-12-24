// The battle unit data file enemy/dark_keeper (Dark Craw): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA dark_keeper_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_dark_keeper("ENEMY_DARK_KEEPER_BASIC_PARAM", UNITATTR_NULL, "ENEMY_DARK_KEEPER_REGIST_STATUS",
                                   2, "darkKeeper_parts", "darkKeeper_init_event", dark_keeper_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
