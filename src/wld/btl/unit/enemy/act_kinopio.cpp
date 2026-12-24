// The battle unit data file enemy/act_kinopio (the Toad of the epilogue's play): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_kinopio_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_act_kinopio("ENEMY_ACT_KINOPIO_BASIC_PARAM", UNITATTR_NULL, "ENEMY_ACT_KINOPIO_REGIST_STATUS",
                                   1, "actKinopio_parts", "actKinopio_init_event", act_kinopio_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
