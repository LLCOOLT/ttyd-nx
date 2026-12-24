// The battle unit data file enemy/burst_wanwan (Red Chomp): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA burst_wanwan_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_KAITEN_HAMMER, "kaiten_hammer_damage_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "blow_damage_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_ATTACK_END_EVENT, "attack_end_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "status_recovery_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "wanwan_first_attack_pos_event"},
    {BATTLEDATAINDEX_EVT_PRE_ENTRY, "wanwan_pre_entry_event"},
    {BATTLEDATAINDEX_EVT_FIRST_ATTACK_ENTRY, "wanwan_first_attack_entry_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_burst_wanwan("ENEMY_BURST_WANWAN_BASIC_PARAM", UNITATTR_NULL,
                                    "ENEMY_BURST_WANWAN_REGIST_STATUS", 9, "burstWanwan_parts",
                                    "burstWanwan_init_event", burst_wanwan_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
