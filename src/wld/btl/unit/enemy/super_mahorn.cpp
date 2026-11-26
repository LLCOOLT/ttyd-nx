// The battle unit data file enemy/super_mahorn: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_mahorn_super = {"スーパーマホーンの分身", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA super_mahorn_data_table[] = {
    {52, "mahorn_subset_dead_event"},
    {61, "mahorn_subset_blow_dead_event"},
    {29, "counter_damage_event"},
    {30, "counter_damage_event"},
    {31, "counter_damage_event"},
    {32, "counter_damage_event"},
    {33, "counter_damage_event"},
    {34, "counter_damage_event"},
    {35, "counter_damage_event"},
    {36, "counter_damage_event"},
    {37, "counter_damage_event"},
    {38, "counter_damage_event"},
    {62, "btldefaultevt_Reaction"},
    {48, "avoid_miss_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA super_mahorn_bunsin_data_table[] = {
    {48, "avoid_miss_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_super_mahorn("ENEMY_SUPER_MAHORN_BASIC_PARAM", 0x4, "ENEMY_SUPER_MAHORN_REGIST_STATUS", 6,
                                    "superMahorn_parts", "superMahorn_init_event", super_mahorn_data_table);

data::UNITFIXDATA unit_super_mahorn_bunsin("ENEMY_SUPER_MAHORN_BUNSIN_BASIC_PARAM", 0x400004,
                                           "ENEMY_SUPER_MAHORN_REGIST_STATUS", 6, "superMahornBunsin_parts",
                                           "mahorn_init_bunsin_event_core", super_mahorn_bunsin_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
