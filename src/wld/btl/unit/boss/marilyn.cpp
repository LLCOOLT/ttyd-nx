// The battle unit data file boss/marilyn: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA marilyn1_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {52, "dead_event"},
    {51, "bossMarilyn_predead_event"},
    {9, "bossMarilyn_attack_declare_event"},
    {0, 0},
};

data::UNITFIXDATA unit_marilyn1("ENEMY_MARILYN1_BASIC_PARAM", 0, "ENEMY_MARILYN1_REGIST_STATUS", 2, "bossMarilyn_parts",
                                "bossMarilyn_init_event", marilyn1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
