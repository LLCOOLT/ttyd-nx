// The battle unit data file enemy/hyper_kuribo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hyper_kuriboo_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hyper_kuriboo("ENEMY_HYPER_KURIBOO_BASIC_PARAM", 0x40000, "ENEMY_HYPER_KURIBOO_REGIST_STATUS", 1,
                                     "parts_hyper_kuribo", "hyperKuribo_init_event", hyper_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
