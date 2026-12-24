// The battle unit data file enemy/act_atomic_teresa (the Atomic Boo of the epilogue's play): fixed data
// for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_atmic_teresa_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_act_atmic_teresa("ENEMY_ACT_ATMIC_TERESA_BASIC_PARAM", UNITATTR_NULL,
                                        "ENEMY_ACT_ATMIC_TERESA_REGIST_STATUS", 1, "actAtomicTeresa_parts",
                                        "actAtomicTeresa_init_event", act_atmic_teresa_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
