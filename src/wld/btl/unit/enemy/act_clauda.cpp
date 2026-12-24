// The battle unit data file enemy/act_clauda (Flurrie in the epilogue's play): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_clauda_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_act_clauda("ENEMY_ACT_CLAUDA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_ACT_CLAUDA_REGIST_STATUS", 1,
                                  "actClauda_parts", "actClauda_init_event", act_clauda_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
