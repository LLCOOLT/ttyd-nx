// The battle unit data file enemy/ac_master (the action command master, 達人キノピオ): fixed data for the battle data
// module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

/** The unit's events by index. */
data::BATTLEDATA ac_master_data_table[] = {
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "ac_master_attack_event_for_vivian"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_tatsujin_kinopio("ENEMY_AC_MASTER_BASIC_PARAM",
                                        UNITATTR_HPGaugeOff | UNITATTR_Noncombatant | UNITATTR_HPInfinity,
                                        "ENEMY_AC_MASTER_REGIST_STATUS", 2, "ac_master_parts", "ac_master_init_event",
                                        ac_master_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
