// The battle unit data file enemy/hannya (Spania): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hannya_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hannya("ENEMY_HANNYA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_HANNYA_REGIST_STATUS", 1,
                              "btl_hannya_parts", "btl_hannya_init_event", hannya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
