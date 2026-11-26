// The battle unit data file boss/rampell: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA bossRampell_data_table_fmario[] = {
    {51, "predead_event_fmario"},
    {52, "dead_event_fmario"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::BATTLEDATA rampell_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_rampell("ENEMY_RAMPELL_BASIC_PARAM", 0, "ENEMY_RAMPELL_REGIST_STATUS", 1, "bossRampell_parts",
                               "bossRampell_init_event", rampell_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
