// The battle unit data file party/clauda: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// The partner's moves (0x7100edf930).
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyClauda_weapons[] = {
    "PARTY_WEAPON_PWD_NORMAL",
    "PARTY_WEAPON_PWD_LV1",
    "PARTY_WEAPON_PWD_LV2",
    "PARTY_WEAPON_PWD_LV3_KUMO",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num`.
// 0x7100714650
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyClaudaMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTableFlat(work, num, partyClauda_weapons);
}

data::BATTLEDATA clauda_data_table[] = {
    {5, "clauda_appeal_event"},
    {6, "attack_audience_event"},
    {1, reinterpret_cast<void*>(partyClaudaMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyClauda_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_clauda("PARTY_CLAUDA_BASIC_PARAM", 0x2000004, "PARTY_CLAUDA_REGIST_STATUS", 1,
                              "unitpartsdata_Party_Clauda", "partyClauda_init_event", clauda_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
