// The battle unit data file npc/lecture_audience (the audience in Professor Frankly's lesson): fixed data
// for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

/** The unit's events by index. */
data::BATTLEDATA lecture_audience_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_lecture_audience("NPC_LECTURE_AUDIENCE_BASIC_PARAM",
                                        UNITATTR_HPGaugeOff | UNITATTR_Noncombatant | UNITATTR_HPInfinity,
                                        "NPC_LECTURE_AUDIENCE_REGIST_STATUS", 1, "lectureAudience_parts",
                                        "lectureAudience_init_event", lecture_audience_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
