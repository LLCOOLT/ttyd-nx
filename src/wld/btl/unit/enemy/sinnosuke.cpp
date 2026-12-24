// The battle unit data file enemy/sinnosuke (Bald Cleft): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA sinnosuke_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_sinnosuke("ENEMY_SINNOSUKE_BASIC_PARAM", UNITATTR_Leader, "ENEMY_SINNOSUKE_REGIST_STATUS", 1,
                                 "btl_sinnosuke_parts", "btl_sinnosuke_init_event", sinnosuke_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
