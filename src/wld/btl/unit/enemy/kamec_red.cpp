// The battle unit data file enemy/kamec_red: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT kamecRed_entry_kamec = {"赤カメックの分身", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA kamecRed_data_table[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {52, "kamec_subset_dead_event"},
    {61, "kamec_subset_blow_dead_event"},
    {48, "avoid_miss_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA kamecRed_data_table_sky[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {52, "kamec_subset_dead_event"},
    {61, "kamec_subset_blow_dead_event"},
    {48, "avoid_miss_event"},
    {16, "dmg_fall_event"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::BATTLEDATA kamecRed_data_table_bunsin[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {48, "avoid_miss_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA kamecRed_data_table_sky_bunsin[] = {
    {62, "btldefaultevt_Reaction_kamec"},
    {48, "avoid_miss_event"},
    {16, "dmg_fall_event"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_kamec_red("ENEMY_KAMEC_RED_BASIC_PARAM", 0, "ENEMY_KAMEC_RED_REGIST_STATUS", 3, "kamecRed_parts",
                                 "kamecRed_init_event", kamecRed_data_table);

data::UNITFIXDATA unit_kamec_red_bunsin("ENEMY_KAMEC_RED_BUNSIN_BASIC_PARAM", 0x400000, "ENEMY_KAMEC_RED_REGIST_STATUS",
                                        3, "kamecRed_parts", "btl_kamec_bunsin_init_event", kamecRed_data_table_bunsin);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
