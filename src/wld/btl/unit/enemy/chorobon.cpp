// The battle unit data file enemy/chorobon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA chorobon_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {28, "chorobon_counter_damage_event"},
    {27, "chorobon_counter_damage_event"},
    {29, "chorobon_counter_damage_event"},
    {30, "chorobon_counter_damage_event"},
    {31, "chorobon_counter_damage_event"},
    {32, "chorobon_counter_damage_event"},
    {33, "chorobon_counter_damage_event"},
    {34, "chorobon_counter_damage_event"},
    {35, "chorobon_counter_damage_event"},
    {36, "chorobon_counter_damage_event"},
    {37, "chorobon_counter_damage_event"},
    {38, "chorobon_counter_damage_event"},
    {50, "btldefaultevt_Dummy"},
    {9, "chorobon_attack_declare_event"},
    {10, "chorobon_attack_end_event"},
    {0, 0},
};

data::UNITFIXDATA unit_chorobon("ENEMY_CHOROBON_BASIC_PARAM", 0x40000, "ENEMY_CHOROBON_REGIST_STATUS", 1,
                                "chorobon_parts", "btl_chorobon_init_event", chorobon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
