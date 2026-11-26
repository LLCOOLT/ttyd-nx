// The battle unit data file boss/gesso_right_arm: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA gesso_right_arm_data_table[] = {
    {26, "counter_damage_event"},
    {27, "counter_damage_event"},
    {28, "counter_damage_event"},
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
    {12, "gesso_arm_damage_pose_event"},
    {52, "gesso_arm_dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_gesso_right_arm("ENEMY_GESSO_RIGHT_ARM_BASIC_PARAM", 0x200000,
                                       "ENEMY_GESSO_RIGHT_ARM_REGIST_STATUS", 1, "bossGessoRightArm_parts",
                                       "bossGessoRightArm_init_event", gesso_right_arm_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
