// The battle unit data file enemy/patapata_fighter (KP Paratroopa): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's second table of events by index; the scripts choose it by its name. */
data::BATTLEDATA patapata_fighter_data_table1[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_patapata_fighter by index. */
data::BATTLEDATA patapata_fighter_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_LOST_FEATHER, "dmg_fall_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "patapata_dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_patapata_fighter("ENEMY_PATAPATA_FIGHTER_BASIC_PARAM", UNITATTR_Fly | UNITATTR_Leader,
                                        "ENEMY_PATAPATA_FIGHTER_REGIST_STATUS", 1, "patapataFighter_parts",
                                        "patapataFighter_init_event", patapata_fighter_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
