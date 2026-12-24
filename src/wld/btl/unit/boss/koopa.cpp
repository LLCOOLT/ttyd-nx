// The battle unit data file boss/koopa (Bowser in chapter 8): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_kamec_obaba = {"カメックオババ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                     math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA koopa_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_koopa("ENEMY_KOOPA_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KOOPA_REGIST_STATUS", 1,
                             "bossKoopa_parts", "bossKoopa_init_event", koopa_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
