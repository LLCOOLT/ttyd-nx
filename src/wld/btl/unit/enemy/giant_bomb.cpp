// The battle unit data file enemy/giant_bomb: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA giant_bomb_data_table[] = {
    {52, "dead_event"},
    {55, "explosion_event"},
    {62, "btldefaultevt_Reaction_HeavyBom"},
    {0, 0},
};

data::UNITFIXDATA unit_giant_bomb("ENEMY_GIANT_BOMB_BASIC_PARAM", 0, "ENEMY_GIANT_BOMB_REGIST_STATUS", 2,
                                  "giantBomb_parts", "giantBomb_init_event", giant_bomb_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
