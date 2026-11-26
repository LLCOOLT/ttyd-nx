// The battle unit data file enemy/iron_sinemon2: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA iron_sinemon2_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_iron_sinemon2("ENEMY_IRON_SINEMON2_BASIC_PARAM", 0x40000, "ENEMY_IRON_SINEMON2_REGIST_STATUS", 1,
                                     "ironSinemon2_parts", "ironSinemon_init_event2", iron_sinemon2_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
