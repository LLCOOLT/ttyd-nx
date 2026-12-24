// The battle unit data file party/vivian (Vivian): fixed data for the battle data module.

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

/** Runs the partner's "hide_end" event when the partner is Vivian, the end of her Veil. */
void VivianHideEnd() {
    BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr && party->m_KindBase == "UNITKIND_PARTY_VIVIAN") {
        as::ContextHandle handle = RunUnitEvent(party->m_ScriptRes, party->m_UnitData->m_ScriptName, party->m_Id,
                                                "hide_end", "hide_end_evt", 0);
        handle->m_BattleUnitId = party->m_Id;
    }
}

/** Runs the partner's "hide_start" event when the partner is Vivian, the start of her Veil. */
void VivianHideStart() {
    BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr && party->m_KindBase == "UNITKIND_PARTY_VIVIAN") {
        as::ContextHandle handle = RunUnitEvent(party->m_ScriptRes, party->m_UnitData->m_ScriptName, party->m_Id,
                                                "hide_start", "hide_start_evt", 0);
        handle->m_BattleUnitId = party->m_Id;
    }
}

/** The partner's moves. */
// FAKE: `used`: without it the optimiser takes the table apart.
__attribute__((used)) const char* partyVivian_weapons[] = {
    "PARTY_WEAPON_PTR_NORMAL",
    "PARTY_WEAPON_PTR_LV1",
    "PARTY_WEAPON_PTR_LV2",
    "PARTY_WEAPON_PTR_LV3",
};

/** Fills the command menu's list with the moves of the partner's rank, from entry `*num` on; counts them in `*num`. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyVivianMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyVivian_weapons);
}

/** The unit's events by index. */
data::BATTLEDATA vivian_data_table[] = {
    {BATTLEDATAINDEX_HIDE_EVENT, "vivian_hide_event"},
    {BATTLEDATAINDEX_APPEAL_EVENT, "vivian_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_CHANGE_PARTY_SPAWN_INIT_EVENT, "partyVivian_change_init_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyVivianMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "vivian_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyVivian_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "party_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_vivian("PARTY_VIVIAN_BASIC_PARAM", UNITATTR_Fly | UNITATTR_HPGaugeOff,
                              "PARTY_VIVIAN_REGIST_STATUS", 2, "unitpartsdata_Party_Vivian", "partyVivian_init_event",
                              vivian_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
