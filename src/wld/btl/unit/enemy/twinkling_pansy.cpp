// The battle unit data file enemy/twinkling_pansy (Amazy Dayzee): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA twinkling_pansy_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_twinkling_pansy("ENEMY_TWINKLING_PANSY_BASIC_PARAM", UNITATTR_NULL,
                                       "ENEMY_TWINKLING_PANSY_REGIST_STATUS", 5, "twinklingPansy_parts",
                                       "twinklingPansy_init_event", twinkling_pansy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
