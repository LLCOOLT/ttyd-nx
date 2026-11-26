// The battle unit data file enemy/gold_chorobon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_chorogun = {"しゅうだんチョロボン", 1, 0x4000004, math::Vec3(75.0f, 0.0f, 0.0f)};

data::BATTLEDATA gold_chorobon_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {26, "gold_chorobon_counter_damage_event"},
    {28, "gold_chorobon_counter_damage_event"},
    {27, "gold_chorobon_counter_damage_event"},
    {29, "gold_chorobon_counter_damage_event"},
    {30, "gold_chorobon_counter_damage_event"},
    {31, "gold_chorobon_counter_damage_event"},
    {32, "gold_chorobon_counter_damage_event"},
    {33, "gold_chorobon_counter_damage_event"},
    {34, "gold_chorobon_counter_damage_event"},
    {35, "gold_chorobon_counter_damage_event"},
    {36, "gold_chorobon_counter_damage_event"},
    {37, "gold_chorobon_counter_damage_event"},
    {38, "gold_chorobon_counter_damage_event"},
    {9, "gold_chorobon_attack_declare_event"},
    {10, "gold_chorobon_attack_end_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gold_chorobon("ENEMY_GOLD_CHOROBON_BASIC_PARAM", 0x40000, "ENEMY_GOLD_CHOROBON_REGIST_STATUS", 1,
                                     "goldChorobon_parts", "goldChorobon_init_event", gold_chorobon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
