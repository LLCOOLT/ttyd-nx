// The battle unit data file enemy/hinnya: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA hinnya_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hinnya("ENEMY_HINNYA_BASIC_PARAM", 0, "ENEMY_HINNYA_REGIST_STATUS", 1, "hinnya_parts",
                              "hinnya_init_event", hinnya_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
