// The battle unit data file boss/gesso (Blooper): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_gesso_left_arm_entry_data = {"ゲッソーの左腕", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                   math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_gesso_right_arm_entry_data = {"ゲッソーの右腕", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                    math::Vec3(0.0f, -1000.0f, 0.0f)};

/** The unit's events by index. */
data::BATTLEDATA gesso_data_table[] = {
    {BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE, "dead_subevent"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "bossGesso_predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "bossGesso_dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gesso("ENEMY_GESSO_BASIC_PARAM", UNITATTR_NoSpin, "ENEMY_GESSO_REGIST_STATUS", 1,
                             "bossGesso_parts", "bossGesso_init_event", gesso_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
