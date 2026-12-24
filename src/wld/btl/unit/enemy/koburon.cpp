// The battle unit data file enemy/koburon (Whacka): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

/** The unit's events by index. */
data::BATTLEDATA koburon_data_table[] = {
    {BATTLEDATAINDEX_RECOVERY_EVENT, "recovery_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_koburon("ENEMY_KOBURON_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KOBURON_REGIST_STATUS", 11,
                               "btl_koburon_parts", "btl_koburon_init_event", koburon_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
