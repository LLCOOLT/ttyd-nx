// The battle unit data file enemy/jyugem (Lakitu): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_togezo = {"トゲゾー", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA jyugem_data_table[] = {
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "avoid_counter_thorn_head_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_jyugem"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_jyugem("ENEMY_JYUGEM_BASIC_PARAM", UNITATTR_Fly, "ENEMY_JYUGEM_REGIST_STATUS", 2,
                              "jyugem_parts", "jyugem_init_event", jyugem_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
