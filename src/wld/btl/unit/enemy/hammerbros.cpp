// The battle unit data file enemy/hammerbros: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hammer_bros_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_hammer_bros("ENEMY_HAMMER_BROS_BASIC_PARAM", 0, "ENEMY_HAMMER_BROS_REGIST_STATUS", 6,
                                   "hammerbros_parts", "hammerbros_init_event", hammer_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
