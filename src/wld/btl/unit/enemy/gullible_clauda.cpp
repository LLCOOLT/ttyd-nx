// The battle unit data file enemy/gullible_clauda: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gullible_clauda_data_table[] = {
    {52, "dead_event_clauda"},
    {62, "btldefaultevt_Reaction_clauda"},
    {0, 0},
};

data::UNITFIXDATA unit_gullible_clauda("ENEMY_GULLIBLE_CLAUDA_BASIC_PARAM", 0x10000000,
                                       "ENEMY_GULLIBLE_CLAUDA_REGIST_STATUS", 1, "gullibleClauda_parts",
                                       "gullibleClauda_init_event", gullible_clauda_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
