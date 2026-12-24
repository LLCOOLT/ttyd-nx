// The battle unit data file enemy/monban (Gus): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA monban_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_monban("ENEMY_MONBAN_BASIC_PARAM", UNITATTR_NULL, "ENEMY_MONBAN_REGIST_STATUS", 2,
                              "monban_parts", "monban_init_event", monban_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
