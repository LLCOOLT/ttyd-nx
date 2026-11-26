// The battle unit data file boss/vivian: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_marilyn = {"マリリン", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_majolyne = {"マジョリン", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA vivian1_data_table[] = {
    {62, "btldefaultevt_Reaction_vivian"},
    {52, "dead_event"},
    {51, "bossVivian_predead_event"},
    {9, "bossVivian_attack_declare_event"},
    {0, 0},
};

data::UNITFIXDATA unit_vivian1("ENEMY_VIVIAN1_BASIC_PARAM", 0, "ENEMY_VIVIAN1_REGIST_STATUS", 2, "bossVivian_parts",
                               "bossVivian_init_event", vivian1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
