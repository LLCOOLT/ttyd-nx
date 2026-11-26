// The battle unit data file enemy/patatogemet: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA patatogemet_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event_pata"},
    {39, "dmg_avoid_counter_thorn_head_event_pata"},
    {50, "dmg_first_attack_pos_event_pata"},
    {0, 0},
};

data::UNITFIXDATA unit_patatogemet("ENEMY_PATATOGEMET_BASIC_PARAM", 0x4, "ENEMY_PATATOGEMET_REGIST_STATUS", 1,
                                   "patatogemet_parts", "patatogemet_init_event", patatogemet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
