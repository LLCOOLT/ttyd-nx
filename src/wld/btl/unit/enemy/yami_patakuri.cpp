// The battle unit data file enemy/yami_patakuri (Paragloomba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's second table of events by index; the scripts choose it by its name. */
data::BATTLEDATA yami_patakuri_data_table1[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_yami_patakuri by index. */
data::BATTLEDATA yami_patakuri_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "patakuri_dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_yami_patakuri("ENEMY_YAMI_PATAKURI_BASIC_PARAM", UNITATTR_Fly | UNITATTR_Leader,
                                     "ENEMY_YAMI_PATAKURI_REGIST_STATUS", 1, "yamiPatakuri_parts",
                                     "yamiPatakuri_init_event", yami_patakuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
