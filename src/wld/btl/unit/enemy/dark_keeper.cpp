// The battle unit data file enemy/dark_keeper: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA dark_keeper_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_dark_keeper("ENEMY_DARK_KEEPER_BASIC_PARAM", 0, "ENEMY_DARK_KEEPER_REGIST_STATUS", 2,
                                   "darkKeeper_parts", "darkKeeper_init_event", dark_keeper_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
