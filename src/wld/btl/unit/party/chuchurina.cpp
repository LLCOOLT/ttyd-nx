// The battle unit data file party/chuchurina: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num` (0x71007140b0).
__attribute__((visibility("hidden"))) void partyChuchurinaMakeWeaponTable(CommandWork* work, s32* num);

data::BATTLEDATA chuchurina_data_table[] = {
    {5, "chuchurina_appeal_event"},
    {6, "attack_audience_event"},
    {1, reinterpret_cast<void*>(partyChuchurinaMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyChuchurina_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_chuchurina("PARTY_CHUCHURINA_BASIC_PARAM", 0x2000000, "PARTY_CHUCHURINA_REGIST_STATUS", 4,
                                  "unitpartsdata_Party_Chuchurina", "partyChuchurina_init_event",
                                  chuchurina_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
