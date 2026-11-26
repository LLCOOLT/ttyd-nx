// The battle unit data file mario/mario: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

data::BATTLEDATA mario_data_table[] = {
    {5, "mario_appeal_event"},
    {6, "mario_attack_audience_event"},
    {50, "btldefaultevt_Dummy"},
    {54, "mario_emergency_revival_event"},
    {52, "mario_dead_event"},
    {69, "mario_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {70, "mario_ride_btl_entry_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_mario("MARIO_MARIO_BASIC_PARAM", 0x2040000, "MARIO_MARIO_REGIST_STATUS", 4,
                             "unitpartsdata_Mario", "mario_init_event", mario_data_table);

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
