// The battle unit data file npc/christine (Goombella in the prologue, before she joins): fixed data for
// the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

/** The unit's events by index. */
data::BATTLEDATA christine_data_table[] = {
    {BATTLEDATAINDEX_LECTURE_STAR_POINT, "lecture_star_point_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "npcChristine_win_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_christine("NPC_CHRISTINE_BASIC_PARAM", UNITATTR_HPGaugeOff | UNITATTR_Noncombatant,
                                 "NPC_CHRISTINE_REGIST_STATUS", 1, "npcChristine_parts", "npcChristine_init_event",
                                 christine_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
