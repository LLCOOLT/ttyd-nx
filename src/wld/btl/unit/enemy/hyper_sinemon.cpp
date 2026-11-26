// The battle unit data file enemy/hyper_sinemon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hyper_sinemon_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hyper_sinemon("ENEMY_HYPER_SINEMON_BASIC_PARAM", 0x40000, "ENEMY_HYPER_SINEMON_REGIST_STATUS", 1,
                                     "hyperSinemon_parts", "hyperSinemon_init_event", hyper_sinemon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
