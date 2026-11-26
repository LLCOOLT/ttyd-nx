// The battle unit data file boss/majolyne_las: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA majolyne4_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {52, "dead_event"},
    {51, "bossMajolyne_predead_event"},
    {9, "bossMajolyne_attack_declare_event"},
    {0, 0},
};

data::UNITFIXDATA unit_majolyne4("ENEMY_MAJOLYNE4_BASIC_PARAM", 0, "ENEMY_MAJOLYNE4_REGIST_STATUS", 2,
                                 "bossMajolyneLas_parts", "bossMajolyneLas_init_event", majolyne4_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
