// The battle unit data file enemy/doku_gassun: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA dokugassun_data_table[] = {
    {45, "counter_event"},
    {61, "blow_dead_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_dokugassun("ENEMY_DOKUGASSUN_BASIC_PARAM", 0x4, "ENEMY_DOKUGASSUN_REGIST_STATUS", 1,
                                  "dokuGassun_parts", "dokuGassun_init_event", dokugassun_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
