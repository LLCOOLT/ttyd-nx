// The battle unit data file enemy/patamet (Parabuzzy): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA patamet_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event_pata"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos_event_pata"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_patamet("ENEMY_PATAMET_BASIC_PARAM", UNITATTR_Fly, "ENEMY_MET_REGIST_STATUS", 1,
                               "btl_patamet_parts", "btl_patamet_init_event", patamet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
