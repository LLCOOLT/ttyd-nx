// The battle unit data file enemy/yami_togedaruma (Dark Bristle): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA yamitogedaruma_data_table[] = {
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "dmg_avoid_counter_thorn_side_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_FRONT, "dmg_avoid_counter_thorn_front_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_yamitogedaruma("ENEMY_YAMITOGEDARUMA_BASIC_PARAM", UNITATTR_NULL,
                                      "ENEMY_YAMITOGEDARUMA_REGIST_STATUS", 1, "yamiTogedaruma_parts",
                                      "yamiTogedaruma_init_event", yamitogedaruma_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
