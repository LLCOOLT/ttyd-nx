// The battle unit data file enemy/doku_gassun (Poison Puff): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA dokugassun_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_POISON, "counter_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_dokugassun("ENEMY_DOKUGASSUN_BASIC_PARAM", UNITATTR_Fly, "ENEMY_DOKUGASSUN_REGIST_STATUS", 1,
                                  "dokuGassun_parts", "dokuGassun_init_event", dokugassun_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
