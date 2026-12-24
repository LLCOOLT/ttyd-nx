// The battle unit data file enemy/pansy (Crazee Dayzee): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA pansy_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_pansy("ENEMY_PANSY_BASIC_PARAM", UNITATTR_NULL, "ENEMY_PANSY_REGIST_STATUS", 5,
                             "btl_pansy_parts", "btl_pansy_init_event", pansy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
