// The battle unit data file enemy/sinnosuke: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA sinnosuke_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_sinnosuke("ENEMY_SINNOSUKE_BASIC_PARAM", 0x40000, "ENEMY_SINNOSUKE_REGIST_STATUS", 1,
                                 "btl_sinnosuke_parts", "btl_sinnosuke_init_event", sinnosuke_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
