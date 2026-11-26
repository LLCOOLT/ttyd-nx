// The battle unit data file npc/bomzou: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

data::BATTLEDATA bomzou_data_table[] = {
    {52, "dead_event"},
    {56, "explosion_event"},
    {67, "end_battle_evt"},
    {0, 0},
};

data::UNITFIXDATA unit_bomzou("NPC_BOMZOU_BASIC_PARAM", 0x12400000, "NPC_BOMZOU_REGIST_STATUS", 1, "npcBomzou_parts",
                              "npcBomzou_init_event", bomzou_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
