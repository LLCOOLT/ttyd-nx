// The battle unit data file enemy/phantom (Phantom Ember): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_phantom = {"ファントム", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                 math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA phantom_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRE_EVENT, "damage_fire_explosion_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_FIRE, "avoid_fire_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_phantom("ENEMY_PHANTOM_BASIC_PARAM", UNITATTR_Fly, "ENEMY_PHANTOM_REGIST_STATUS", 2,
                               "phantom_parts", "phantom_init_event", phantom_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
