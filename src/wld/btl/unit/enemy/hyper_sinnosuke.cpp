// The battle unit data file enemy/hyper_sinnosuke: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hyper_sinnosuke_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hyper_sinnosuke("ENEMY_HYPER_SINNOSUKE_BASIC_PARAM", 0x40000,
                                       "ENEMY_HYPER_SINNOSUKE_REGIST_STATUS", 1, "hyperSinnosuke_parts",
                                       "hyperSinnosuke_init_event", hyper_sinnosuke_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
