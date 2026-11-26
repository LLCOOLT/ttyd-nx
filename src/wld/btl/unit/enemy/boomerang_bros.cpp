// The battle unit data file enemy/boomerang_bros: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA boomerang_bros_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_boomerang_bros("ENEMY_BOOMERANG_BROS_BASIC_PARAM", 0, "ENEMY_BOOMERANG_BROS_REGIST_STATUS", 4,
                                      "boomerangBros_parts", "boomerangBros_init_event", boomerang_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
