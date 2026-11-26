// The battle unit data file enemy/patakuri: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA patakuri_data_table1[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA patakuri_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {16, "dmg_fall_event"},
    {50, "patakuri_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_patakuri("ENEMY_PATAKURI_BASIC_PARAM", 0x40004, "ENEMY_PATAKURI_REGIST_STATUS", 1,
                                "btl_patakuri_parts", "btl_patakuri_init_event", patakuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
