// The battle unit data file boss/gundan_zako_group3: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA gundan_zako_group3_data_table[] = {
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_group3("ENEMY_GUNDAN_ZAKO_GROUP3_BASIC_PARAM", 0x200000,
                                          "ENEMY_GUNDAN_ZAKO_GROUP3_REGIST_STATUS", 1, "bossGundanZakoGroup3_parts",
                                          "bossGundanZakoGroup3_init_event", gundan_zako_group3_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
