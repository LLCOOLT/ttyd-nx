// The battle unit data file enemy/crimson_patamet: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA crimson_patamet_data_table[] = {
    {16, "dmg_fall_event_pata"},
    {50, "dmg_first_attack_pos_event_pata"},
    {0, 0},
};

data::UNITFIXDATA unit_crimson_patamet("ENEMY_CRIMSON_PATAMET_BASIC_PARAM", 0x4, "ENEMY_CRIMSON_MET_REGIST_STATUS", 1,
                                       "btl_crimson_patamet_parts", "btl_crimson_patamet_init_event",
                                       crimson_patamet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
