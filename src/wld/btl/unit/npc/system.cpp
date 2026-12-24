// The battle unit data file npc/system (the unit that runs the battle's own scripts): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

/** The unit's events by index. */
data::BATTLEDATA system_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_system("NPC_SYSTEM_BASIC_PARAM",
                              UNITATTR_HPGaugeOff | UNITATTR_Noncombatant | UNITATTR_HPInfinity,
                              "NPC_SYSTEM_REGIST_STATUS", 1, "system_parts", "system_init_event", system_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
