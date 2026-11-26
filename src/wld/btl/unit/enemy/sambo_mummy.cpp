// The battle unit data file enemy/sambo_mummy: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT sambo_mummy_entry_sambo = {"サンボ", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_sambo_mummy = {"サンボマミー", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA sambo_mummy_data_table[] = {
    {62, "btldefaultevt_Reaction_Sambo"},
    {39, "dmg_avoid_counter_thorn_side_event"},
    {41, "dmg_avoid_counter_thorn_side_event"},
    {21, "damage_event_bodylost"},
    {20, "damage_event_bodylost_blow"},
    {18, "damage_event_bodylost"},
    {50, "btldefaultevt_Dummy"},
    {57, "damage_swallow_body"},
    {0, 0},
};

data::UNITFIXDATA unit_sambo_mummy("ENEMY_SAMBO_MUMMY_BASIC_PARAM", 0, "ENEMY_SAMBO_MUMMY_REGIST_STATUS", 5,
                                   "samboMummy_parts", "samboMummy_init_event", sambo_mummy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
