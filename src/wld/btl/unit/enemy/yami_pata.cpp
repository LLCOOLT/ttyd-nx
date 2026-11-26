// The battle unit data file enemy/yami_pata: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA yami_pata_data_table1[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA yami_pata_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event"},
    {50, "patapata_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_yami_pata("ENEMY_YAMI_PATA_BASIC_PARAM", 0x40004, "ENEMY_YAMI_PATA_REGIST_STATUS", 1,
                                 "yamiPata_parts", "yamiPata_init_event", yami_pata_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
