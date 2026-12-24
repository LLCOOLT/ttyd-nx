// The battle unit data file enemy/churantalar (Arantula): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA churantalar_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "blow_dead_event"},
    {BATTLEDATAINDEX_EVT_BATTLE_END, "battle_end_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "dmg_first_attack_pos"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE, "piders_damage_pose_event"},
    {BATTLEDATAINDEX_ATTACK_END_EVENT, "attack_end_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_churantalar("ENEMY_CHURANTALAR_BASIC_PARAM", UNITATTR_Fly, "ENEMY_CHURANTALAR_REGIST_STATUS",
                                   8, "churantalar_parts", "churantalar_init_event", churantalar_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
