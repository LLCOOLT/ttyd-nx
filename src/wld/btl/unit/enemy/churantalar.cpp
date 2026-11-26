// The battle unit data file enemy/churantalar: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA churantalar_data_table[] = {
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

data::UNITFIXDATA unit_churantalar("ENEMY_CHURANTALAR_BASIC_PARAM", 0x4, "ENEMY_CHURANTALAR_REGIST_STATUS", 8,
                                   "churantalar_parts", "churantalar_init_event", churantalar_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
