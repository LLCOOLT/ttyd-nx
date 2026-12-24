// The battle unit data file enemy/lecture_christine (Goombella in Professor Frankly's lesson): fixed data
// for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_lecture_frankli = {"レクチャー腐乱栗", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE,
                                         math::Vec3(0.0f, 0.0f, -45.0f)};

/** The unit's events by index. */
data::BATTLEDATA lecture_christine_data_table[] = {
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "lecture_christine_ac_counter_damage_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_lecture_christine("ENEMY_LECTURE_CHRISTINE_BASIC_PARAM", UNITATTR_HPGaugeOff,
                                         "ENEMY_LECTURE_CHRISTINE_REGIST_STATUS", 1, "lectureChristine_parts",
                                         "lectureChristine_init_event", lecture_christine_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
