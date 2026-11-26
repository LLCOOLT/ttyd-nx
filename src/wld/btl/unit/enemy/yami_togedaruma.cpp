// The battle unit data file enemy/yami_togedaruma: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA yamitogedaruma_data_table[] = {
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {41, "dmg_avoid_counter_thorn_side_event"},
    {40, "dmg_avoid_counter_thorn_front_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_yamitogedaruma("ENEMY_YAMITOGEDARUMA_BASIC_PARAM", 0, "ENEMY_YAMITOGEDARUMA_REGIST_STATUS", 1,
                                      "yamiTogedaruma_parts", "yamiTogedaruma_init_event", yamitogedaruma_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
