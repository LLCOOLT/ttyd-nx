// The battle unit data file enemy/gullible_christine: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gullible_christine_data_table[] = {
    {52, "dead_event_christine"},
    {62, "btldefaultevt_Reaction_christine"},
    {0, 0},
};

data::UNITFIXDATA unit_gullible_christine("ENEMY_GULLIBLE_CHRISTINE_BASIC_PARAM", 0x10000000,
                                          "ENEMY_GULLIBLE_CHRISTINE_REGIST_STATUS", 1, "gullibleChristine_parts",
                                          "gullibleChristine_init_event", gullible_christine_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
