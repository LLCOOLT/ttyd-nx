// The battle unit data file enemy/crimson_patamet (Red Parabuzzy): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA crimson_patamet_data_table[] = {
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event_pata"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos_event_pata"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_crimson_patamet("ENEMY_CRIMSON_PATAMET_BASIC_PARAM", UNITATTR_Fly,
                                       "ENEMY_CRIMSON_MET_REGIST_STATUS", 1, "btl_crimson_patamet_parts",
                                       "btl_crimson_patamet_init_event", crimson_patamet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
