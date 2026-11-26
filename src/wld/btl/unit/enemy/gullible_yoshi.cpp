// The battle unit data file enemy/gullible_yoshi: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gullible_yoshi_data_table[] = {
    {52, "dead_event_yoshi"},
    {62, "btldefaultevt_Reaction_yoshi"},
    {0, 0},
};

data::UNITFIXDATA unit_gullible_yoshi("ENEMY_GULLIBLE_YOSHI_BASIC_PARAM", 0x10000000,
                                      "ENEMY_GULLIBLE_YOSHI_REGIST_STATUS", 1, "gullibleYoshi_parts",
                                      "gullibleYoshi_init_event", gullible_yoshi_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
