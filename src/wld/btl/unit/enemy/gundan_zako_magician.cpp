// The battle unit data file enemy/gundan_zako_magician (X-Naut PhD): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA gundan_zako_magician_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gundan_zako_magician("ENEMY_GUNDAN_ZAKO_MAGICIAN_BASIC_PARAM", UNITATTR_NULL,
                                            "ENEMY_GUNDAN_ZAKO_MAGICIAN_REGIST_STATUS", 2, "gundanZakoMagician_parts",
                                            "gundanZakoMagician_init_event", gundan_zako_magician_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
