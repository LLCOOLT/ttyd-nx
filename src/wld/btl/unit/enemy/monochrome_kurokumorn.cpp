// The battle unit data file enemy/monochrome_kurokumorn (Dark Puff): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA monochrome_kurokumorn_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THUNDER, "counter_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_monochrome_kurokumorn("ENEMY_MONOCHROME_KUROKUMORN_BASIC_PARAM", UNITATTR_Fly,
                                             "ENEMY_MONOCHROME_KUROKUMORN_REGIST_STATUS", 1,
                                             "monochromeKurokumorn_parts", "monochromeKurokumorn_init_event",
                                             monochrome_kurokumorn_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
