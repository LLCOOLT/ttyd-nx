// The battle unit data file enemy/monban: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA monban_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_monban("ENEMY_MONBAN_BASIC_PARAM", 0, "ENEMY_MONBAN_REGIST_STATUS", 2, "monban_parts",
                              "monban_init_event", monban_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
