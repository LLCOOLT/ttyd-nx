// The battle unit data file enemy/fire_bros: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA fire_bros_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_fire_bros("ENEMY_FIRE_BROS_BASIC_PARAM", 0, "ENEMY_FIRE_BROS_REGIST_STATUS", 7, "fireBros_parts",
                                 "fireBros_init_event", fire_bros_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
