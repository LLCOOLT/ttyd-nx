// The battle unit data file boss/vivian (Vivian in chapter 2): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_marilyn = {"マリリン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                 math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_majolyne = {"マジョリン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                  math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA vivian1_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_vivian"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "bossVivian_predead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "bossVivian_attack_declare_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_vivian1("ENEMY_VIVIAN1_BASIC_PARAM", UNITATTR_NULL, "ENEMY_VIVIAN1_REGIST_STATUS", 2,
                               "bossVivian_parts", "bossVivian_init_event", vivian1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
