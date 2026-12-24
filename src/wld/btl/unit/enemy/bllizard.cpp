// The battle unit data file enemy/bllizard (Ice Puff): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA bllizard_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_ICE, "counter_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_bllizard("ENEMY_BLLIZARD_BASIC_PARAM", UNITATTR_Fly, "ENEMY_BLLIZARD_REGIST_STATUS", 1,
                                "bllizard_parts", "bllizard_init_event", bllizard_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
