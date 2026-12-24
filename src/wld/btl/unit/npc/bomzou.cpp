// The battle unit data file npc/bomzou (a Bob-omb of Admiral Bobbery's Bomb Squad): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace npc {

/** The unit's events by index. */
data::BATTLEDATA bomzou_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_BOMZOU_EXPLOSION_EVENT, "explosion_event"},
    {BATTLEDATAINDEX_EVT_BATTLE_END, "end_battle_evt"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_bomzou("NPC_BOMZOU_BASIC_PARAM",
                              UNITATTR_NoDispDamage | UNITATTR_HPGaugeOff | UNITATTR_Noncombatant,
                              "NPC_BOMZOU_REGIST_STATUS", 1, "npcBomzou_parts", "npcBomzou_init_event",
                              bomzou_data_table);

}  // namespace npc
}  // namespace unit
}  // namespace btl
}  // namespace wld
