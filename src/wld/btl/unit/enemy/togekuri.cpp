// The battle unit data file enemy/togekuri: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA togekuri_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_togekuri("ENEMY_TOGEKURI_BASIC_PARAM", 0x40000, "ENEMY_TOGEKURI_REGIST_STATUS", 1,
                                "togekuri_parts", "togekuri_init_event", togekuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
