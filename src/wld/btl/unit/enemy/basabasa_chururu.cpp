// The battle unit data file enemy/basabasa_chururu (Swoopula): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA basabasa_chururu_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_basabasa"},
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
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_EVT_FIRST_ATTACK_ENTRY, "first_attack_entry_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_basabasa_chururu("ENEMY_BASABASA_CHURURU_BASIC_PARAM",
                                        UNITATTR_Ceil | UNITATTR_Leader | UNITATTR_LookCamera,
                                        "ENEMY_BASABASA_CHURURU_REGIST_STATUS", 1, "basabasaChururu_parts",
                                        "basabasaChururu_init_event", basabasa_chururu_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
