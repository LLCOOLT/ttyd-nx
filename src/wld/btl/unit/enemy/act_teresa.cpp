// The battle unit data file enemy/act_teresa (the Boo of the epilogue's play): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_teresa_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_act_teresa("ENEMY_ACT_TERESA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_ACT_TERESA_REGIST_STATUS", 1,
                                  "actTeresa_parts", "actTeresa_init_event", act_teresa_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
