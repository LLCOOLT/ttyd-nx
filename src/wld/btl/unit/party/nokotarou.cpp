// The battle unit data file party/nokotarou: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

/** The partner's moves. */
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyNokotarou_weapons[] = {
    "PARTY_WEAPON_PNK_NORMAL_ATTACK",
    "PARTY_WEAPON_PNK_SYUBIBIN_KOURA",
    "PARTY_WEAPON_PNK_LV2",
    "PARTY_WEAPON_PNK_LV3_TSURANUKI",
};

/**
 * Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting them in
 * `*num`. A weapon whose menu icon is `icon` rather than the weapon's own.
 */
static inline void AddNokotarouWeapon(CommandWork* work, s32* num, s32 idx, const char* icon) {
    work->m_Weapons[*num].m_ItemIndex = -1;
    strcpy(work->m_Weapons[*num].m_ItemId, "ITEM_NULL");
    work->m_Weapons[*num].m_Weapon = data::g_WeaponTable.Find(partyNokotarou_weapons[idx]);
    work->m_Weapons[*num].m_Enable = false;
    work->m_Weapons[*num].m_Icon = icon;
    strcpy(work->m_Weapons[*num].m_Name, work->m_Weapons[*num].m_Weapon->m_MsgName);
    (*num)++;
}

/**
 * Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting them in
 * `*num`.
 */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyNokotarouMakeWeaponTable(CommandWork* work, s32* num) {
    BTLUNIT* partyUnit = g_BattleWork->getParty();
    s32 partyId = g_BattleWork->getPartyId(partyUnit->m_Kind);
    s32 level = pouch::g_PouchData->party[partyId].lv;
    AddNokotarouWeapon(work, num, 0, "ICON_ID_BATTLE_PARTY_WAZA");
    if (level >= 0) {
        AddNokotarouWeapon(work, num, 1, "ICON_ID_BATTLE_PARTY_WAZA_1");
        if (level >= 1) {
            AddPartyWeapon(work, num, partyNokotarou_weapons, 2);
            if (level >= 2) {
                AddPartyWeapon(work, num, partyNokotarou_weapons, 3);
            }
        }
    }
}

data::ENTRYUNIT entry_koura = {"コウラのマモリ", BTL_BELONG_PLAYER, seq::UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE,
    math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA nokotarou_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "nokotarou_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_CHANGE_PARTY_SPAWN_INIT_EVENT, "change_party_spawn_init_event"},
    {BATTLEDATAINDEX_DMG_TURN_EVENT, "dmg_turn_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyNokotarouMakeWeaponTable},
    {BATTLEDATAINDEX_WAKEUP_EVENT, "wakeup_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyNokotarou_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "partyNokotarou_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_EVT_EMERGENCY_RECOVERY_BEFORE, "nokotarou_evergency_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_nokotarou("PARTY_NOKOTAROU_BASIC_PARAM", 0x2000000, "PARTY_NOKOTAROU_REGIST_STATUS", 1,
                                 "unitpartsdata_Party_Nokotarou", "partyNokotarou_init_event", nokotarou_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
