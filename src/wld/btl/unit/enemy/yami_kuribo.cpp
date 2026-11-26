// The battle unit data file enemy/yami_kuribo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA yami_kuriboo_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_yami_kuriboo("ENEMY_YAMI_KURIBOO_BASIC_PARAM", 0x40000, "ENEMY_YAMI_KURIBOO_REGIST_STATUS", 1,
                                    "parts_yami_kuribo", "yamiKuribo_init_event", yami_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
