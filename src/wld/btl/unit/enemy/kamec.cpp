// The battle unit data file enemy/kamec: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT btl_kamec_entry_kamec = {"カメックの分身", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA btl_kamec_data_table[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {52, "kamec_subset_dead_event"},
    {61, "kamec_subset_blow_dead_event"},
    {48, "avoid_miss_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA btl_kamec_data_table_sky[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {52, "kamec_subset_dead_event"},
    {61, "kamec_subset_blow_dead_event"},
    {48, "avoid_miss_event"},
    {16, "dmg_fall_event"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::BATTLEDATA btl_kamec_data_table_bunsin[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {48, "avoid_miss_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA btl_kamec_data_table_sky_bunsin[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {48, "avoid_miss_event"},
    {16, "dmg_fall_event"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_kamec("ENEMY_KAMEC_BASIC_PARAM", 0, "ENEMY_KAMEC_REGIST_STATUS", 3, "btl_kamec_parts",
                             "btl_kamec_init_event", btl_kamec_data_table);

data::UNITFIXDATA unit_kamec_bunsin("ENEMY_KAMEC_BUNSIN_BASIC_PARAM", 0x400000, "ENEMY_KAMEC_REGIST_STATUS", 3,
                                    "btl_kamec_parts", "btl_kamec_bunsin_init_event", btl_kamec_data_table_bunsin);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
