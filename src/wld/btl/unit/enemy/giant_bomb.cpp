// The battle unit data file enemy/giant_bomb (Bob-ulk): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA giant_bomb_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_HEAVY_BOMB_EXPLOSION_EVENT, "explosion_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_HeavyBom"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_giant_bomb("ENEMY_GIANT_BOMB_BASIC_PARAM", UNITATTR_NULL, "ENEMY_GIANT_BOMB_REGIST_STATUS", 2,
                                  "giantBomb_parts", "giantBomb_init_event", giant_bomb_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
