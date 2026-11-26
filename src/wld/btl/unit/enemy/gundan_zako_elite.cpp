// The battle unit data file enemy/gundan_zako_elite: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gundan_zako_elite_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {8, "gundanZako_recover_event"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_elite("ENEMY_GUNDAN_ZAKO_ELITE_BASIC_PARAM", 0,
                                         "ENEMY_GUNDAN_ZAKO_ELITE_REGIST_STATUS", 1, "gundanZakoElite_parts",
                                         "gundanZakoElite_init_event", gundan_zako_elite_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
