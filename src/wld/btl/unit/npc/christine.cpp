// The battle unit data file npc/christine: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

data::BATTLEDATA christine_data_table[] = {
    {78, "lecture_star_point_event"},
    {69, "npcChristine_win_event"},
    {0, 0},
};

data::UNITFIXDATA unit_christine("NPC_CHRISTINE_BASIC_PARAM", 0x12000000, "NPC_CHRISTINE_REGIST_STATUS", 1,
                                 "npcChristine_parts", "npcChristine_init_event", christine_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
