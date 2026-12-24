// The battle unit data file enemy/kamec (Magikoopa and his double): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT btl_kamec_entry_kamec = {"カメックの分身", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                         math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_kamec by index. */
data::BATTLEDATA btl_kamec_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "kamec_subset_dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "kamec_subset_blow_dead_event"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit flies. */
data::BATTLEDATA btl_kamec_data_table_sky[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "kamec_subset_dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "kamec_subset_blow_dead_event"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_kamec_bunsin by index. */
data::BATTLEDATA btl_kamec_data_table_bunsin[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The flying double's events by index. */
data::BATTLEDATA btl_kamec_data_table_sky_bunsin[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec"},
    {BATTLEDATAINDEX_DMG_AVOID_MISS, "avoid_miss_event"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kamec("ENEMY_KAMEC_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KAMEC_REGIST_STATUS", 3,
                             "btl_kamec_parts", "btl_kamec_init_event", btl_kamec_data_table);

data::UNITFIXDATA unit_kamec_bunsin("ENEMY_KAMEC_BUNSIN_BASIC_PARAM", UNITATTR_NoDispDamage,
                                    "ENEMY_KAMEC_REGIST_STATUS", 3, "btl_kamec_parts", "btl_kamec_bunsin_init_event",
                                    btl_kamec_data_table_bunsin);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
