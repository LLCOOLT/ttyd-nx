// The battle unit data file enemy/monochrome_kurokumorn: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA monochrome_kurokumorn_data_table[] = {
    {44, "counter_event"},
    {61, "blow_dead_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_monochrome_kurokumorn("ENEMY_MONOCHROME_KUROKUMORN_BASIC_PARAM", 0x4,
                                             "ENEMY_MONOCHROME_KUROKUMORN_REGIST_STATUS", 1,
                                             "monochromeKurokumorn_parts", "monochromeKurokumorn_init_event",
                                             monochrome_kurokumorn_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
