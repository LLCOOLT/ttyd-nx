// The battle unit data file enemy/lecture_frankli (Professor Frankly in his first lesson): fixed data for
// the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA lecture_frankli_data_table[] = {
    {BATTLEDATAINDEX_LECTURE_WEAPON_JUMP, "MARIO_WEAPON_LECTURE_JUMP"},
    {BATTLEDATAINDEX_LECTURE_WEAPON_HAMMER, "MARIO_WEAPON_LECTURE_HAMMER"},
    {BATTLEDATAINDEX_EVT_LECTURE_END, "lecture_end_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_lecture_frankli("ENEMY_LECTURE_FRANKLI_BASIC_PARAM",
                                       UNITATTR_HPGaugeOff | UNITATTR_Noncombatant,
                                       "ENEMY_LECTURE_FRANKLI_REGIST_STATUS", 1, "lectureFrankli_parts",
                                       "lectureFrankli_init_event", lecture_frankli_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
