// The battle unit data file enemy/hannya: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hannya_data_table[] = {
    {39, "dmg_avoid_counter_thorn_head_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hannya("ENEMY_HANNYA_BASIC_PARAM", 0, "ENEMY_HANNYA_REGIST_STATUS", 1, "btl_hannya_parts",
                              "btl_hannya_init_event", hannya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
