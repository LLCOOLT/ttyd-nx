// The battle unit data file enemy/killer: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA killer_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_killer("ENEMY_KILLER_BASIC_PARAM", 0x4, "ENEMY_KILLER_REGIST_STATUS", 1, "btl_killer_parts",
                              "btl_killer_init_event", killer_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
