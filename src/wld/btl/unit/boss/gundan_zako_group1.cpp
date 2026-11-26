// The battle unit data file boss/gundan_zako_group1: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA gundan_zako_group1_data_table[] = {
    {20, "damage_event_kaiten_hammer"},
    {52, "dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_group1("ENEMY_GUNDAN_ZAKO_GROUP1_BASIC_PARAM", 0x200000,
                                          "ENEMY_GUNDAN_ZAKO_GROUP1_REGIST_STATUS", 1, "bossGundanZakoGroup1_parts",
                                          "bossGundanZakoGroup1_init_event", gundan_zako_group1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
