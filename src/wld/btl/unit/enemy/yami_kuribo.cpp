// The battle unit data file enemy/yami_kuribo (Gloomba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA yami_kuriboo_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_yami_kuriboo("ENEMY_YAMI_KURIBOO_BASIC_PARAM", UNITATTR_Leader,
                                    "ENEMY_YAMI_KURIBOO_REGIST_STATUS", 1, "parts_yami_kuribo",
                                    "yamiKuribo_init_event", yami_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
