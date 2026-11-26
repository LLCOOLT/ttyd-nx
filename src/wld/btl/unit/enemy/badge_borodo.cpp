// The battle unit data file enemy/badge_borodo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA badge_borodo_data_table[] = {
    {61, "borodo_blow_dead_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_badge_borodo("ENEMY_BADGE_BORODO_BASIC_PARAM", 0, "ENEMY_BADGE_BORODO_REGIST_STATUS", 1,
                                    "badgeBorodo_parts", "badgeBorodo_init_event", badge_borodo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
