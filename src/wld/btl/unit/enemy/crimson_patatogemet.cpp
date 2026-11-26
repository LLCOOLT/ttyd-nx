// The battle unit data file enemy/crimson_patatogemet: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA crimson_patatogemet_data_table[] = {
    {16, "dmg_fall_event_pata"},
    {39, "dmg_avoid_counter_thorn_head_event_pata"},
    {50, "dmg_first_attack_pos_event_pata"},
    {0, 0},
};

data::UNITFIXDATA unit_crimson_patatogemet("ENEMY_CRIMSON_PATATOGEMET_BASIC_PARAM", 0x4,
                                           "ENEMY_CRIMSON_TOGEMET_REGIST_STATUS", 1, "crimson_patatogemet_parts",
                                           "crimson_patatogemet_init_event", crimson_patatogemet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
