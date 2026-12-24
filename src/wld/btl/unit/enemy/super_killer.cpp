// The battle unit data file enemy/super_killer (Bombshell Bill): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA super_killer_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_super_killer("ENEMY_SUPER_KILLER_BASIC_PARAM", UNITATTR_Fly,
                                    "ENEMY_SUPER_KILLER_REGIST_STATUS", 1, "superKiller_parts",
                                    "superKiller_init_event", super_killer_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
