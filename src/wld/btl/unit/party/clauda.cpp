// The battle unit data file party/clauda (Flurrie): fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

/** The partner's moves. */
// FAKE: `used`: without it the optimiser takes the table apart.
__attribute__((used)) const char* partyClauda_weapons[] = {
    "PARTY_WEAPON_PWD_NORMAL",
    "PARTY_WEAPON_PWD_LV1",
    "PARTY_WEAPON_PWD_LV2",
    "PARTY_WEAPON_PWD_LV3_KUMO",
};

/** Fills the command menu's list with the moves of the partner's rank, from entry `*num` on; counts them in `*num`. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyClaudaMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTableFlat(work, num, partyClauda_weapons);
}

/** The unit's events by index. */
data::BATTLEDATA clauda_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "clauda_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyClaudaMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyClauda_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "party_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_clauda("PARTY_CLAUDA_BASIC_PARAM", UNITATTR_Fly | UNITATTR_HPGaugeOff,
                              "PARTY_CLAUDA_REGIST_STATUS", 1, "unitpartsdata_Party_Clauda", "partyClauda_init_event",
                              clauda_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
