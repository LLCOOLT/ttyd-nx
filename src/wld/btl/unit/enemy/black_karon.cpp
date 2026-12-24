// The battle unit data file enemy/black_karon (Dark Bones): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT black_karon_entry_honenoko = {"ホネノコ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                              math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT black_karon_entry_karon = {"カロン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                           math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA black_karon_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_karon"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FAKE_DEAD_EVENT, "fake_dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_black_karon("ENEMY_BLACK_KARON_BASIC_PARAM", UNITATTR_Undead,
                                   "ENEMY_BLACK_KARON_REGIST_STATUS", 6, "blackKaron_parts", "blackKaron_init_event",
                                   black_karon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
