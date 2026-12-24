// The battle unit data file enemy/crimson_patatogemet (Red Spiky Parabuzzy): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA crimson_patatogemet_data_table[] = {
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event_pata"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event_pata"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos_event_pata"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_crimson_patatogemet("ENEMY_CRIMSON_PATATOGEMET_BASIC_PARAM", UNITATTR_Fly,
                                           "ENEMY_CRIMSON_TOGEMET_REGIST_STATUS", 1, "crimson_patatogemet_parts",
                                           "crimson_patatogemet_init_event", crimson_patatogemet_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
