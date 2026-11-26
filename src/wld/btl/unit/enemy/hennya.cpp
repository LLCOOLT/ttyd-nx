// The battle unit data file enemy/hennya: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hennya_data_table[] = {
    {39, "dmg_avoid_counter_thorn_head_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hennya("ENEMY_HENNYA_BASIC_PARAM", 0, "ENEMY_HENNYA_REGIST_STATUS", 1, "hennya_parts",
                              "hennya_init_event", hennya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
