// The battle unit data file enemy/mahorn_custom (Elite Wizzerd and its double): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_mahorn_custom = {"マホーンカスタムの分身", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                       math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_mahorn_custom by index. */
data::BATTLEDATA mahorn_custom_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "mahorn_subset_dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "mahorn_subset_blow_dead_event"},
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
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_mahorn_custom_bunsin by index. */
data::BATTLEDATA mahorn_custom_bunsin_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_mahorn_custom("ENEMY_MAHORN_CUSTOM_BASIC_PARAM", UNITATTR_Fly,
                                     "ENEMY_MAHORN_CUSTOM_REGIST_STATUS", 6, "mahornCustom_parts",
                                     "mahornCustom_init_event", mahorn_custom_data_table);

data::UNITFIXDATA unit_mahorn_custom_bunsin("ENEMY_MAHORN_CUSTOM_BUNSIN_BASIC_PARAM",
                                            UNITATTR_Fly | UNITATTR_NoDispDamage, "ENEMY_MAHORN_CUSTOM_REGIST_STATUS",
                                            6, "mahornCustomBunsin_parts", "mahorn_init_bunsin_event_core",
                                            mahorn_custom_bunsin_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
