// The battle unit data file enemy/gundan_zako_elite (Elite X-Naut): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_elite_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "gundanZako_recover_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_elite("ENEMY_GUNDAN_ZAKO_ELITE_BASIC_PARAM", UNITATTR_NULL,
                                         "ENEMY_GUNDAN_ZAKO_ELITE_REGIST_STATUS", 1, "gundanZakoElite_parts",
                                         "gundanZakoElite_init_event", gundan_zako_elite_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
