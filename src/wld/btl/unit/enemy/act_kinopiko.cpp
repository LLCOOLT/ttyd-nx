// The battle unit data file enemy/act_kinopiko (the Toadette of the epilogue's play): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_kinopiko_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_act_kinopiko("ENEMY_ACT_KINOPIKO_BASIC_PARAM", UNITATTR_NULL,
                                    "ENEMY_ACT_KINOPIKO_REGIST_STATUS", 1, "actKinopiko_parts",
                                    "actKinopiko_init_event", act_kinopiko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
