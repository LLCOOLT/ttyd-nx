// The battle unit data file enemy/ura_nokonoko (Shady Koopa): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA ura_noko_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_ura_noko("ENEMY_URA_NOKO_BASIC_PARAM", UNITATTR_Leader, "ENEMY_URA_NOKO_REGIST_STATUS", 1,
                                "uraNokonoko_parts", "uraNokonoko_init_event", ura_noko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
