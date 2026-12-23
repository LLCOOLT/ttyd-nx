// The battle unit data file party/vivian: fixed data for the battle data module.

#include "as/context.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// Runs the partner's "hide_end" event when the partner is Vivian, the end of her Veil.
// 0x7100715220
void VivianHideEnd() {
    BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr && party->m_KindBase == "UNITKIND_PARTY_VIVIAN") {
        as::ContextHandle handle = RunUnitEvent(party->m_ScriptRes, party->m_UnitData->m_ScriptName, party->m_Id,
                                                "hide_end", "hide_end_evt", 0);
        handle->m_BattleUnitId = party->m_Id;
    }
}

// Runs the partner's "hide_start" event when the partner is Vivian, the start of her Veil.
// 0x7100715320
void VivianHideStart() {
    BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr && party->m_KindBase == "UNITKIND_PARTY_VIVIAN") {
        as::ContextHandle handle = RunUnitEvent(party->m_ScriptRes, party->m_UnitData->m_ScriptName, party->m_Id,
                                                "hide_start", "hide_start_evt", 0);
        handle->m_BattleUnitId = party->m_Id;
    }
}

// The partner's moves (0x7100edf978).
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyVivian_weapons[] = {
    "PARTY_WEAPON_PTR_NORMAL",
    "PARTY_WEAPON_PTR_LV1",
    "PARTY_WEAPON_PTR_LV2",
    "PARTY_WEAPON_PTR_LV3",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num`.
// 0x7100715420
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyVivianMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyVivian_weapons);
}

data::BATTLEDATA vivian_data_table[] = {
    {3, "vivian_hide_event"},
    {5, "vivian_appeal_event"},
    {6, "attack_audience_event"},
    {4, "partyVivian_change_init_event"},
    {1, reinterpret_cast<void*>(partyVivianMakeWeaponTable)},
    {27, "vivian_counter_damage_event"},
    {28, "vivian_counter_damage_event"},
    {29, "vivian_counter_damage_event"},
    {30, "vivian_counter_damage_event"},
    {31, "vivian_counter_damage_event"},
    {32, "vivian_counter_damage_event"},
    {33, "vivian_counter_damage_event"},
    {34, "vivian_counter_damage_event"},
    {35, "vivian_counter_damage_event"},
    {36, "vivian_counter_damage_event"},
    {37, "vivian_counter_damage_event"},
    {50, "btldefaultevt_Dummy"},
    {68, "partyVivian_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_vivian("PARTY_VIVIAN_BASIC_PARAM", 0x2000004, "PARTY_VIVIAN_REGIST_STATUS", 2,
                              "unitpartsdata_Party_Vivian", "partyVivian_init_event", vivian_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
