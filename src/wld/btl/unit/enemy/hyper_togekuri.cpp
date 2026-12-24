// The battle unit data file enemy/hyper_togekuri (Hyper Spiky Goomba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hyper_togekuri_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hyper_togekuri("ENEMY_HYPER_TOGEKURI_BASIC_PARAM", UNITATTR_Leader,
                                      "ENEMY_HYPER_TOGEKURI_REGIST_STATUS", 1, "hyperTogekuri_parts",
                                      "hyperTogekuri_init_event", hyper_togekuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
