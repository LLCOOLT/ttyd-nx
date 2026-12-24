// The battle unit data file enemy/togezo (Spiny): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** Also the table of the hyper togezo, whose fixed data is constant. */
extern data::BATTLEDATA togezo_data_table[];

data::UNITFIXDATA unit_togezo("ENEMY_TOGEZO_BASIC_PARAM", UNITATTR_NULL, "ENEMY_TOGEZO_REGIST_STATUS", 1,
                              "togezo_parts", "togezo_init_event", togezo_data_table);

/** The events of unit_togezo by index. */
data::BATTLEDATA togezo_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "dmg_avoid_counter_thorn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit lies on its back. */
data::BATTLEDATA togezo_data_table_turn[] = {
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit guards. */
data::BATTLEDATA togezo_data_table_guard[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "dmg_avoid_counter_thorn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
