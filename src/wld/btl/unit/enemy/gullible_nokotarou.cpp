// The battle unit data file enemy/gullible_nokotarou: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gullible_nokotarou_data_table[] = {
    {52, "dead_event_nokotarou"},
    {15, "dmg_turn_event"},
    {62, "btldefaultevt_Reaction_nokotarou"},
    {0, 0},
};

data::UNITFIXDATA unit_gullible_nokotarou("ENEMY_GULLIBLE_NOKOTAROU_BASIC_PARAM", 0x10000000,
                                          "ENEMY_GULLIBLE_NOKOTAROU_REGIST_STATUS", 1, "gullibleNokotarou_parts",
                                          "gullibleNokotarou_init_event", gullible_nokotarou_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
