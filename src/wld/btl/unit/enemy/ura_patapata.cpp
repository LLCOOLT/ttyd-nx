// The battle unit data file enemy/ura_patapata: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA ura_pata_data_table1[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA ura_pata_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event"},
    {50, "patapata_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_ura_pata("ENEMY_URA_PATA_BASIC_PARAM", 0x40004, "ENEMY_URA_PATA_REGIST_STATUS", 1,
                                "uraPatapata_parts", "uraPatapata_init_event", ura_pata_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
