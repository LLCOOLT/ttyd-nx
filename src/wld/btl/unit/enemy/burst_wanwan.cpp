// The battle unit data file enemy/burst_wanwan: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA burst_wanwan_data_table[] = {
    {52, "dead_event"},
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
    {20, "kaiten_hammer_damage_event"},
    {61, "blow_damage_event"},
    {9, "attack_declare_event"},
    {10, "attack_end_event"},
    {8, "status_recovery_event"},
    {50, "wanwan_first_attack_pos_event"},
    {73, "wanwan_pre_entry_event"},
    {74, "wanwan_first_attack_entry_event"},
    {0, 0},
};

data::UNITFIXDATA unit_burst_wanwan("ENEMY_BURST_WANWAN_BASIC_PARAM", 0, "ENEMY_BURST_WANWAN_REGIST_STATUS", 9,
                                    "burstWanwan_parts", "burstWanwan_init_event", burst_wanwan_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
