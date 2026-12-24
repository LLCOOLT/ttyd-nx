// The battle unit data file enemy/heavy_bom (Bulky Bob-omb): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA heavy_bom_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_HEAVY_BOMB_EXPLOSION_EVENT, "explosion_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_HeavyBom"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_heavy_bom("ENEMY_HEAVY_BOM_BASIC_PARAM", UNITATTR_NULL, "ENEMY_HEAVY_BOM_REGIST_STATUS", 2,
                                 "heavyBom_parts", "heavyBom_init_event", heavy_bom_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
