// The battle unit data file enemy/bubble (Lava Bubble): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_bubble = {"バブル", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA bubble_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRE_EVENT, "damage_fire_explosion_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_FIRE, "avoid_fire_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_bubble("ENEMY_BUBBLE_BASIC_PARAM", UNITATTR_Fly, "ENEMY_BUBBLE_REGIST_STATUS", 2,
                              "btl_bubble_parts", "btl_bubble_init_event", bubble_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
