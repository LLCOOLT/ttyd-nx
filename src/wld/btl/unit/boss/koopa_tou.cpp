// The battle unit data file boss/koopa_tou (Bowser in Glitzville): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA koopa_tou_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_koopa_tou("ENEMY_KOOPA_TOU_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KOOPA_TOU_REGIST_STATUS", 1,
                                 "bossKoopaTou_parts", "bossKoopaTou_init_event", koopa_tou_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
