// The battle unit data file enemy/pansy: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA pansy_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_pansy("ENEMY_PANSY_BASIC_PARAM", 0, "ENEMY_PANSY_REGIST_STATUS", 5, "btl_pansy_parts",
                             "btl_pansy_init_event", pansy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
