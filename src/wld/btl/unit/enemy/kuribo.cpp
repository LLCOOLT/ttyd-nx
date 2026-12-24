// The battle unit data file enemy/kuribo (Goomba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA data_table_kuribo[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kuriboo("ENEMY_KURIBOO_BASIC_PARAM", UNITATTR_Leader, "ENEMY_KURIBOO_REGIST_STATUS", 1,
                               "parts_kuribo", "kuribo_init_event", data_table_kuribo);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
