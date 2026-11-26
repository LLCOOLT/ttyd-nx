// The battle unit data file enemy/faker_mario_gra: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA faker_mario_gra_data_table[] = {
    {52, "dead_event_fmario"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_faker_mario_gra("ENEMY_FAKER_MARIO_GRA_BASIC_PARAM", 0, "ENEMY_FAKER_MARIO_GRA_REGIST_STATUS", 1,
                                       "fakerMarioGra_parts", "fakerMarioGra_init_event", faker_mario_gra_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
