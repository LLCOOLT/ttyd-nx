// The battle unit data file enemy/hinnya (Spinia): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hinnya_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hinnya("ENEMY_HINNYA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_HINNYA_REGIST_STATUS", 1,
                              "hinnya_parts", "hinnya_init_event", hinnya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
