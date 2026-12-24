// The battle unit data file enemy/ura_patapata (Shady Paratroopa): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's second table of events by index; the scripts choose it by its name. */
data::BATTLEDATA ura_pata_data_table1[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_ura_pata by index. */
data::BATTLEDATA ura_pata_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "patapata_dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_ura_pata("ENEMY_URA_PATA_BASIC_PARAM", UNITATTR_Fly | UNITATTR_Leader,
                                "ENEMY_URA_PATA_REGIST_STATUS", 1, "uraPatapata_parts", "uraPatapata_init_event",
                                ura_pata_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
