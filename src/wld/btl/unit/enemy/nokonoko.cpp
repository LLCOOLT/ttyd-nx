// The battle unit data file enemy/nokonoko (Koopa Troopa): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA nokonoko_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_nokonoko("ENEMY_NOKONOKO_BASIC_PARAM", UNITATTR_Leader, "ENEMY_NOKONOKO_REGIST_STATUS", 1,
                                "nokonoko_parts", "bt_nokonoko_init_event", nokonoko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
