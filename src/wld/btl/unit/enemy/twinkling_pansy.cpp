// The battle unit data file enemy/twinkling_pansy: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA twinkling_pansy_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_twinkling_pansy("ENEMY_TWINKLING_PANSY_BASIC_PARAM", 0, "ENEMY_TWINKLING_PANSY_REGIST_STATUS", 5,
                                       "twinklingPansy_parts", "twinklingPansy_init_event", twinkling_pansy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
