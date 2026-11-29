// The battle unit data file enemy/koburon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

data::BATTLEDATA koburon_data_table[] = {
    {8, "recovery_event"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

// 0x710083eb30: the file's static initialiser fills the two.
data::UNITFIXDATA unit_koburon("ENEMY_KOBURON_BASIC_PARAM", 0, "ENEMY_KOBURON_REGIST_STATUS", 11, "btl_koburon_parts",
                               "btl_koburon_init_event", koburon_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
