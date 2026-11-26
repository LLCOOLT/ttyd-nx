// The battle unit data file enemy/sinemon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA sinemon_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_sinemon("ENEMY_SINEMON_BASIC_PARAM", 0x40000, "ENEMY_SINEMON_REGIST_STATUS", 1,
                               "btl_sinemon_parts", "btl_sinemon_init_event", sinemon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
