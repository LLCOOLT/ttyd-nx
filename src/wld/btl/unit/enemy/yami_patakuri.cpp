// The battle unit data file enemy/yami_patakuri: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA yami_patakuri_data_table1[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA yami_patakuri_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event"},
    {50, "patakuri_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_yami_patakuri("ENEMY_YAMI_PATAKURI_BASIC_PARAM", 0x40004, "ENEMY_YAMI_PATAKURI_REGIST_STATUS", 1,
                                     "yamiPatakuri_parts", "yamiPatakuri_init_event", yami_patakuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
