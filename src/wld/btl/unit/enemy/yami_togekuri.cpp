// The battle unit data file enemy/yami_togekuri: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA yami_togekuri_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_yami_togekuri("ENEMY_YAMI_TOGEKURI_BASIC_PARAM", 0x40000, "ENEMY_YAMI_TOGEKURI_REGIST_STATUS", 1,
                                     "yamiTogekuri_parts", "yamiTogekuri_init_event", yami_togekuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
