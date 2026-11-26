// The battle unit data file enemy/patapata: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA patapata_data_table1[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA patapata_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event"},
    {50, "patapata_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_patapata("ENEMY_PATAPATA_BASIC_PARAM", 0x40004, "ENEMY_PATAPATA_REGIST_STATUS", 1,
                                "btl_patapata_parts", "btl_patapata_init_event", patapata_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
