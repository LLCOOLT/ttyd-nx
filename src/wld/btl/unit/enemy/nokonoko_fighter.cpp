// The battle unit data file enemy/nokonoko_fighter: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA nokonoko_fighter_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_nokonoko_fighter("ENEMY_NOKONOKO_FIGHTER_BASIC_PARAM", 0x40000,
                                        "ENEMY_NOKONOKO_FIGHTER_REGIST_STATUS", 1, "nokonokoFighter_parts",
                                        "nokonokoFighter_init_event", nokonoko_fighter_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
