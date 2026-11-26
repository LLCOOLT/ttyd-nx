// The battle unit data file enemy/posion_pakkun: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA poison_pakkun_data_table[] = {
    {62, "btldefaultevt_Reaction_Pakkun"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {28, "counter_damage_event"},
    {27, "counter_damage_event"},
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
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_poison_pakkun("ENEMY_POISON_PAKKUN_BASIC_PARAM", 0, "ENEMY_POISON_PAKKUN_REGIST_STATUS", 1,
                                     "posionPakkun_parts", "posionPakkun_init_event", poison_pakkun_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
