// The battle unit data file enemy/basabasa_chururu: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA basabasa_chururu_data_table[] = {
    {62, "btldefaultevt_Reaction_basabasa"},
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
    {50, "dmg_first_attack_pos"},
    {74, "first_attack_entry_event"},
    {0, 0},
};

data::UNITFIXDATA unit_basabasa_chururu("ENEMY_BASABASA_CHURURU_BASIC_PARAM", 0x4040002,
                                        "ENEMY_BASABASA_CHURURU_REGIST_STATUS", 1, "basabasaChururu_parts",
                                        "basabasaChururu_init_event", basabasa_chururu_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
