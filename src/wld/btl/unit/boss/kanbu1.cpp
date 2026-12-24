// The battle unit data file boss/kanbu1 (Lord Crump in the prologue): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_npc_christine = {"NPCクリスチーヌ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE,
                                       math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA kanbu1_data_table[] = {
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kanbu1("ENEMY_KANBU1_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KANBU1_REGIST_STATUS", 1,
                              "bossKanbu1_parts", "bossKanbu1_init_event", kanbu1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
