// The battle unit data file enemy/lecture_christine: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_lecture_frankli = {"レクチャー腐乱栗", 2, 0x4000001, math::Vec3(0.0f, 0.0f, -45.0f)};

data::BATTLEDATA lecture_christine_data_table[] = {
    {38, "lecture_christine_ac_counter_damage_event"},
    {0, 0},
};

data::UNITFIXDATA unit_lecture_christine("ENEMY_LECTURE_CHRISTINE_BASIC_PARAM", 0x2000000,
                                         "ENEMY_LECTURE_CHRISTINE_REGIST_STATUS", 1, "lectureChristine_parts",
                                         "lectureChristine_init_event", lecture_christine_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
