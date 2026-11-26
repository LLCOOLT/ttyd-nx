// The battle unit data file enemy/patamet: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA patamet_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event_pata"},
    {50, "dmg_first_attack_pos_event_pata"},
    {0, 0},
};

data::UNITFIXDATA unit_patamet("ENEMY_PATAMET_BASIC_PARAM", 0x4, "ENEMY_MET_REGIST_STATUS", 1, "btl_patamet_parts",
                               "btl_patamet_init_event", patamet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
