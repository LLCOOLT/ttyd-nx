// The battle unit data file enemy/red_honenoko (Red Bones): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT red_honenoko_entry_honenoko = {"ホネノコ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                               math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA red_honenoko_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_karon"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FAKE_DEAD_EVENT, "fake_dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_red_honenoko("ENEMY_RED_HONENOKO_BASIC_PARAM", UNITATTR_Undead,
                                    "ENEMY_RED_HONENOKO_REGIST_STATUS", 4, "redHonenoko_parts",
                                    "redHonenoko_init_event", red_honenoko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
