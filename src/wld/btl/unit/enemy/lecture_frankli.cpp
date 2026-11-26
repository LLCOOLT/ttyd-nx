// The battle unit data file enemy/lecture_frankli: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA lecture_frankli_data_table[] = {
    {75, "MARIO_WEAPON_LECTURE_JUMP"},
    {76, "MARIO_WEAPON_LECTURE_HAMMER"},
    {77, "lecture_end_event"},
    {0, 0},
};

data::UNITFIXDATA unit_lecture_frankli("ENEMY_LECTURE_FRANKLI_BASIC_PARAM", 0x12000000,
                                       "ENEMY_LECTURE_FRANKLI_REGIST_STATUS", 1, "lectureFrankli_parts",
                                       "lectureFrankli_init_event", lecture_frankli_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
