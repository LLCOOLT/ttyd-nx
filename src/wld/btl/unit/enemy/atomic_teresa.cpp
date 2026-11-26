// The battle unit data file enemy/atomic_teresa: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA atmic_teresa_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_atmic_teresa("ENEMY_ATMIC_TERESA_BASIC_PARAM", 0x4, "ENEMY_ATMIC_TERESA_REGIST_STATUS", 1,
                                    "atomicTeresa_parts", "atomicTeresa_init_event", atmic_teresa_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
