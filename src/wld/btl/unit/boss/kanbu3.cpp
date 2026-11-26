// The battle unit data file boss/kanbu3: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_kenkyu = {"軍団ザコ魔法使い", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group1 = {"集団軍団ザコ１", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group2 = {"集団軍団ザコ２", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group3 = {"集団軍団ザコ３", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA kanbu3_data_table[] = {
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::BATTLEDATA bossKanbu3_data_table2[] = {
    {50, "btldefaultevt_Dummy"},
    {62, "btldefaultevt_Reaction"},
    {29, "bossKanbu3_counter_damage_event"},
    {30, "bossKanbu3_counter_damage_event"},
    {31, "bossKanbu3_counter_damage_event"},
    {32, "bossKanbu3_counter_damage_event"},
    {33, "bossKanbu3_counter_damage_event"},
    {34, "bossKanbu3_counter_damage_event"},
    {35, "bossKanbu3_counter_damage_event"},
    {36, "bossKanbu3_counter_damage_event"},
    {37, "bossKanbu3_counter_damage_event"},
    {38, "bossKanbu3_counter_damage_event"},
    {0, 0},
};

data::UNITFIXDATA unit_kanbu3("ENEMY_KANBU3_BASIC_PARAM", 0, "ENEMY_KANBU3_REGIST_STATUS", 1, "bossKanbu3_parts",
                              "bossKanbu3_init_event", kanbu3_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
