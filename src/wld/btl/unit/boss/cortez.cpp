// The battle unit data file boss/cortez: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_claw = {"コルテスの爪", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_rapier = {"コルテスのレイピア", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_sword = {"コルテスのソード", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_saber = {"コルテスのサーベル", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA cortez_data_table[] = {
    {11, "cortez_damage_sub_event"},
    {51, "cortez_predead_event"},
    {52, "cortez_dead_event"},
    {79, "mode2_honeduka_damage_event"},
    {38, "cortez_ac_counter_damage_event"},
    {41, "avoid_thorn_event"},
    {39, "avoid_thorn_event"},
    {8, "cortez_recovery_event"},
    {0, 0},
};

data::UNITFIXDATA unit_cortez("ENEMY_CORTEZ_BASIC_PARAM", 0x200000, "ENEMY_CORTEZ_REGIST_STATUS", 19,
                              "bossCortez_parts", "bossCortez_init_event", cortez_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
