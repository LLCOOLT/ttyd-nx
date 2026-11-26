// The battle unit data file party/christine: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num` (0x7100713770).
__attribute__((visibility("hidden"))) void partyChristineMakeWeaponTable(CommandWork* work, s32* num);

data::BATTLEDATA christine_data_table[] = {
    {5, "christine_appeal_event"},
    {6, "partyChristine_attack_audience_event"},
    {1, reinterpret_cast<void*>(partyChristineMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyChristine_reborn_event"},
    {69, "partyChristine_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_christine("PARTY_CHRISTINE_BASIC_PARAM", 0x2000000, "PARTY_CHRISTINE_REGIST_STATUS", 1,
                                 "unitpartsdata_Party_Christine", "partyChristine_init_event", christine_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
