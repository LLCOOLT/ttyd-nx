// The battle unit data file boss/batten_satellite (Grodus X, the satellites of Sir Grodus): fixed data for
// the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA batten_satellite_data_table[] = {
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "dmg_counter_event"},
    {BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_batten_satellite("ENEMY_BATTEN_SATELLITE_BASIC_PARAM", UNITATTR_Fly,
                                        "ENEMY_BATTEN_SATELLITE_REGIST_STATUS", 1, "bossBattenSatellite_parts",
                                        "bossBattenSatellite_init_event", batten_satellite_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
