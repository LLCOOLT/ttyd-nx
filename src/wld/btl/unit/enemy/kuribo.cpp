// The battle unit data file enemy/kuribo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA data_table_kuribo[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_kuriboo("ENEMY_KURIBOO_BASIC_PARAM", 0x40000, "ENEMY_KURIBOO_REGIST_STATUS", 1, "parts_kuribo",
                               "kuribo_init_event", data_table_kuribo);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
