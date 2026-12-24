// The battle unit data file enemy/hennya (Spunia): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hennya_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hennya("ENEMY_HENNYA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_HENNYA_REGIST_STATUS", 1,
                              "hennya_parts", "hennya_init_event", hennya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
