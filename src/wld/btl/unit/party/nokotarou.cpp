// The battle unit data file party/nokotarou: fixed data for the battle data module.

#include "wld/btl/command.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

// The partner's moves (0x7100edf958).
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyNokotarou_weapons[] = {
    "PARTY_WEAPON_PNK_NORMAL_ATTACK",
    "PARTY_WEAPON_PNK_SYUBIBIN_KOURA",
    "PARTY_WEAPON_PNK_LV2",
    "PARTY_WEAPON_PNK_LV3_TSURANUKI",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num`.
// 0x7100714bf0
// A weapon whose menu icon is `icon` rather than the weapon's own.
static inline void AddNokotarouWeapon(CommandWork* work, s32* num, s32 idx, const char* icon) {
    work->m_Weapons[*num].m_ItemIndex = -1;
    strcpy(work->m_Weapons[*num].m_ItemId, "ITEM_NULL");
    work->m_Weapons[*num].m_Weapon = data::g_WeaponTable.Find(partyNokotarou_weapons[idx]);
    work->m_Weapons[*num].m_Enable = false;
    work->m_Weapons[*num].m_Icon = icon;
    strcpy(work->m_Weapons[*num].m_Name, work->m_Weapons[*num].m_Weapon->m_MsgName);
    (*num)++;
}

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

data::ENTRYUNIT entry_koura = {"コウラのマモリ", 0, 0x4000001, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA nokotarou_data_table[] = {
    {5, "nokotarou_appeal_event"},
    {6, "attack_audience_event"},
    {4, "change_party_spawn_init_event"},
    {15, "dmg_turn_event"},
    {1, reinterpret_cast<void*>(partyNokotarouMakeWeaponTable)},
    {2, "wakeup_event"},
    {50, "btldefaultevt_Dummy"},
    {68, "partyNokotarou_reborn_event"},
    {69, "partyNokotarou_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {72, "nokotarou_evergency_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_nokotarou("PARTY_NOKOTAROU_BASIC_PARAM", 0x2000000, "PARTY_NOKOTAROU_REGIST_STATUS", 1,
                                 "unitpartsdata_Party_Nokotarou", "partyNokotarou_init_event", nokotarou_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
