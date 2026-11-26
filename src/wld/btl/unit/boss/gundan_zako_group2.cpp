// The battle unit data file boss/gundan_zako_group2: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA gundan_zako_group2_data_table[] = {
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_group2("ENEMY_GUNDAN_ZAKO_GROUP2_BASIC_PARAM", 0x200002,
                                          "ENEMY_GUNDAN_ZAKO_GROUP2_REGIST_STATUS", 1, "bossGundanZakoGroup2_parts",
                                          "bossGundanZakoGroup2_init_event", gundan_zako_group2_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
