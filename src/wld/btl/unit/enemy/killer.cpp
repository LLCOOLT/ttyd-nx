// The battle unit data file enemy/killer (Bullet Bill): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA killer_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_killer("ENEMY_KILLER_BASIC_PARAM", UNITATTR_Fly, "ENEMY_KILLER_REGIST_STATUS", 1,
                              "btl_killer_parts", "btl_killer_init_event", killer_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
