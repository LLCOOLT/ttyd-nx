// The battle unit data file boss/koopa_tou: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA koopa_tou_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_koopa_tou("ENEMY_KOOPA_TOU_BASIC_PARAM", 0, "ENEMY_KOOPA_TOU_REGIST_STATUS", 1,
                                 "bossKoopaTou_parts", "bossKoopaTou_init_event", koopa_tou_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
