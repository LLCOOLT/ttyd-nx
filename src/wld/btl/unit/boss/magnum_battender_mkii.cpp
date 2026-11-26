// The battle unit data file boss/magnum_battender_mkii: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_rocket_punch_Mkii = {"マグナムバッテンダーmkIIのロケットパンチ", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA rocket_punch_mkii_data_table[] = {
    {52, "arm_dead_event"},
    {0, 0},
};

data::BATTLEDATA magnum_battender_mkii_data_table[] = {
    {51, "predead_event"},
    {52, "dead_event"},
    {20, "kaiten_hammer_damage_event"},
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
    {0, 0},
};

data::UNITFIXDATA unit_magnum_battender_mkii("ENEMY_MAGNUM_BATTENDER_MKII_BASIC_PARAM", 0,
                                             "ENEMY_MAGNUM_BATTENDER_MKII_REGIST_STATUS", 3,
                                             "bossMagnumBattenderMkii_parts", "bossMagnumBattenderMkii_init_event",
                                             magnum_battender_mkii_data_table);

data::UNITFIXDATA unit_rocket_punch_mkii("ENEMY_ROCKET_PUNCH_MKII_BASIC_PARAM", 0x4,
                                         "ENEMY_ROCKET_PUNCH_MKII_REGIST_STATUS", 1, "bossMagnumBattenderMkii_parts_r",
                                         "bossMagnumBattenderMkii_init_event_r", rocket_punch_mkii_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
