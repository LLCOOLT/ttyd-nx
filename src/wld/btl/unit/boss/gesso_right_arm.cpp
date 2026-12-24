// The battle unit data file boss/gesso_right_arm (Blooper's right tentacle): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA gesso_right_arm_data_table[] = {
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE, "gesso_arm_damage_pose_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "gesso_arm_dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gesso_right_arm("ENEMY_GESSO_RIGHT_ARM_BASIC_PARAM", UNITATTR_NoSpin,
                                       "ENEMY_GESSO_RIGHT_ARM_REGIST_STATUS", 1, "bossGessoRightArm_parts",
                                       "bossGessoRightArm_init_event", gesso_right_arm_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
