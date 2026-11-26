// The battle unit data file enemy/togezo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

// Also the table of the hyper togezo, whose fixed data is constant.
extern data::BATTLEDATA togezo_data_table[];

data::UNITFIXDATA unit_togezo("ENEMY_TOGEZO_BASIC_PARAM", 0, "ENEMY_TOGEZO_REGIST_STATUS", 1, "togezo_parts",
                              "togezo_init_event", togezo_data_table);

data::BATTLEDATA togezo_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_event"},
    {41, "dmg_avoid_counter_thorn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA togezo_data_table_turn[] = {
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA togezo_data_table_guard[] = {
    {39, "dmg_avoid_counter_thorn_event"},
    {41, "dmg_avoid_counter_thorn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
