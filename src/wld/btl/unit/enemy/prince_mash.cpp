// The battle unit data file enemy/prince_mash: fixed data for the battle data module (the unit
// kinds プリンス・マッシュ and its double, and the double's entry).

#include "math/vector.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

data::BATTLEDATA prince_mash_data_table[] = {
    {50, "btldefaultevt_Dummy"},
    {9, "attack_declare_event"},
    {62, "btldefaultevt_Reaction"},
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
    {46, "avoid_dodge_event"},
    {12, "damage_pose_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::BATTLEDATA prince_mash_bunsin_data_table[] = {
    {9, "attack_declare_event"},
    {62, "btldefaultevt_Reaction"},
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

// Hidden: the battle data module reaches it with adrp/add (src/wld/btl/data/main_units.cpp).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) data::ENTRYUNIT entry_prince_mash = {
    "プリンス・マッシュの分身", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::UNITFIXDATA unit_prince_mush("ENEMY_PRINCE_MASH_BASIC_PARAM", 0, "ENEMY_PRINCE_MASH_REGIST_STATUS", 1,
                                   "btl_prince_mash_parts", "prince_mash_init_event", prince_mash_data_table);

data::UNITFIXDATA unit_prince_mush_bunshin("ENEMY_PRINCE_MASH_BUNSIN_BASIC_PARAM", 0x400000,
                                           "ENEMY_PRINCE_MASH_REGIST_STATUS", 1, "btl_prince_mash_bunsin_parts",
                                           "prince_mash_bunsin_init_event", prince_mash_bunsin_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
