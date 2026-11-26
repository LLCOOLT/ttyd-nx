// The battle unit data file npc/lecture_audience: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

data::BATTLEDATA lecture_audience_data_table[] = {
    {0, 0},
};

data::UNITFIXDATA unit_lecture_audience("NPC_LECTURE_AUDIENCE_BASIC_PARAM", 0x52000000,
                                        "NPC_LECTURE_AUDIENCE_REGIST_STATUS", 1, "lectureAudience_parts",
                                        "lectureAudience_init_event", lecture_audience_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
