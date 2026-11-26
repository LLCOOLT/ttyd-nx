// The battle unit data file party/yoshi: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num` (0x71007162f0).
__attribute__((visibility("hidden"))) void partyYoshiMakeWeaponTable(CommandWork* work, s32* num);

data::BATTLEDATA yoshi_data_table[] = {
    {5, "yoshi_appeal_event"},
    {6, "attack_audience_event"},
    {1, reinterpret_cast<void*>(partyYoshiMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyYoshi_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {70, "partyYoshi_ride_btl_entry_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_yoshi("PARTY_YOSHI_BASIC_PARAM", 0x2000000, "PARTY_YOSHI_REGIST_STATUS", 7,
                             "unitpartsdata_Party_Yoshi", "partyYoshi_init_event", yoshi_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
