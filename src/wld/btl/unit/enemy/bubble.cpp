// The battle unit data file enemy/bubble: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_bubble = {"バブル", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA bubble_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {13, "damage_fire_explosion_event"},
    {42, "avoid_fire_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_bubble("ENEMY_BUBBLE_BASIC_PARAM", 0x4, "ENEMY_BUBBLE_REGIST_STATUS", 2, "btl_bubble_parts",
                              "btl_bubble_init_event", bubble_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
