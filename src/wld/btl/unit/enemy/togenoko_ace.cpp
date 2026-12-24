// The battle unit data file enemy/togenoko_ace (Dark Koopatrol): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_togenoko_ace = {"トゲノコエース", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                      math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_togenoko_ace by index. */
data::BATTLEDATA togenokoAce_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit lies on its back. */
data::BATTLEDATA togenokoAce_data_table_turn[] = {
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events by index while the unit guards. */
data::BATTLEDATA togenokoAce_data_table_guard[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_togenoko_ace("ENEMY_TOGENOKO_ACE_BASIC_PARAM", UNITATTR_NULL,
                                    "ENEMY_TOGENOKO_ACE_REGIST_STATUS", 1, "togenokoAce_parts",
                                    "togenokoAce_init_event", togenokoAce_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
