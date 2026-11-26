// The battle unit data file enemy/hyper_jyugem: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_togezo_hyper = {"ハイパートゲゾー", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA hyper_jyugem_data_table[] = {
    {39, "avoid_counter_thorn_head_event"},
    {62, "btldefaultevt_Reaction_jyugem"},
    {50, "dmg_first_attack_pos_event"},
    {0, 0},
};

data::UNITFIXDATA unit_hyper_jyugem("ENEMY_HYPER_JYUGEM_BASIC_PARAM", 0x4, "ENEMY_HYPER_JYUGEM_REGIST_STATUS", 2,
                                    "hyperJyugem_parts", "hyperJyugem_init_event", hyper_jyugem_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
