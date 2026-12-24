// The battle unit data file boss/cortez_rapier (Cortez's rapier): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA cortez_rapier_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "cortez_damage_sub_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "cortez_weapon_dead_event"},
    {BATTLEDATAINDEX_ORIGINAL, "cortez_weapon_break_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "cortez_weapon_blow_dead_event"},
    {BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE, "cortez_weapon_blow_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "cortez_weapon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "avoid_thorn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "avoid_thorn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_FRONT, "avoid_thorn_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_cortez_rapier("ENEMY_CORTEZ_RAPIER_BASIC_PARAM", UNITATTR_Fly | UNITATTR_HPGaugeOff,
                                     "ENEMY_CORTEZ_RAPIER_REGIST_STATUS", 1, "bossCortezRapier_parts",
                                     "bossCortezRapier_init_event", cortez_rapier_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
