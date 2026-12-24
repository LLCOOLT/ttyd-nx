// The battle unit data file enemy/kamec_green (Green Magikoopa and his double): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT kamecGreen_entry_kamec = {"緑カメックの分身", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                          math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_kamec_green by index. */
data::BATTLEDATA kamecGreen_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "kamec_subset_dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "kamec_subset_blow_dead_event"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit flies. */
data::BATTLEDATA kamecGreen_data_table_sky[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "kamec_subset_dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "kamec_subset_blow_dead_event"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_kamec_green_bunsin by index. */
data::BATTLEDATA kamecGreen_data_table_bunsin[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The flying double's events by index. */
data::BATTLEDATA kamecGreen_data_table_sky_bunsin[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kamec_green("ENEMY_KAMEC_GREEN_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KAMEC_GREEN_REGIST_STATUS",
                                   3, "kamecGreen_parts", "kamecGreen_init_event", kamecGreen_data_table);

data::UNITFIXDATA unit_kamec_green_bunsin("ENEMY_KAMEC_GREEN_BUNSIN_BASIC_PARAM", UNITATTR_NoDispDamage,
                                          "ENEMY_KAMEC_GREEN_REGIST_STATUS", 3, "kamecGreen_parts",
                                          "btl_kamec_bunsin_init_event", kamecGreen_data_table_bunsin);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
