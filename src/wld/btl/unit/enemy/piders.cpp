// The battle unit data file enemy/piders: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA piders_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {52, "dead_event"},
    {61, "blow_dead_event"},
    {67, "battle_end_event"},
    {50, "dmg_first_attack_pos"},
    {9, "attack_declare_event"},
    {12, "piders_damage_pose_event"},
    {10, "attack_end_event"},
    {0, 0},
};

data::UNITFIXDATA unit_piders("ENEMY_PIDERS_BASIC_PARAM", 0x4, "ENEMY_PIDERS_REGIST_STATUS", 8, "btl_piders_parts",
                              "btl_piders_init_event", piders_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
