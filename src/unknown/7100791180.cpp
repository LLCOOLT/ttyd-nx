// What a battle drops: the coins for Mario's HP and FP and the item (the file name is not known).

#include <cstring>
#include <random>
#include "as/string.h"
#include "math/random.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {

namespace {

// The drop table called `name` of the drop data, or null.
inline const BattleCoinDropRate* FindCoinTable(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    const data::NamedTable* table = static_cast<const data::NamedTable*>(
        data::g_DropDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    for (; table->m_Name != nullptr; table++) {
        if (std::strcmp(table->m_Name, name) == 0) {
            return static_cast<const BattleCoinDropRate*>(table->m_Data);
        }
    }
    return nullptr;
}

inline s32 RollPercent() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

// The coins `rate` drops for `value` of `max`.
inline s32 RollCoins(const BattleCoinDropRate* rate, s32 value, s32 max) {
    s32 percent = 0;
    if (max != 0) {
        percent = value * 100 / max;
    }
    if (percent > 99) {
        percent = 100;
    }

    s32 coins = 0;
    for (; rate->m_Percent != 0; rate++) {
        if (percent <= rate->m_Percent) {
            if (RollPercent() < rate->m_Chance) {
                for (s32 i = rate->m_Rolls; i != 0; i--) {
                    if (RollPercent() < rate->m_RollChance) {
                        coins++;
                    }
                }
            }
            break;
        }
    }
    return coins;
}

// What DecideBattleRewards drops.
enum {
    DROP_NONE = 0,
    DROP_HELD_ITEM = 1,
    DROP_PARTY_ITEM = 2,
};

}  // namespace

// 0x7100791180
void DecideBattleRewards(FieldBattleInfo* info) {
    BattleSetData* set = info->m_SetData;
    const BattleSetGroup* group = set->m_Group;
    const BattleCoinDropRate* hpTable = FindCoinTable(group->m_HpCoinTable);
    const BattleCoinDropRate* fpTable = FindCoinTable(group->m_FpCoinTable);

    unit::BTLUNIT* mario = g_BattleWork->getMario();
    set->m_HpCoin = 0;
    set->m_HpCoin = RollCoins(hpTable, mario->m_Hp, mario->m_MaxHp);
    set->m_FpCoin = 0;
    set->m_FpCoin = RollCoins(fpTable, mario->m_Fp, mario->m_MaxFp);

    // The item weights only count once the story is past "STG0_16".
    pouch::GswEvent event;
    bool started = event.CompareNo(as::string("STG0_16").c_str()) == 1;

    s32 badges = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_ITEM_DERU") {
            badges++;
        }
    }

    s32 partyWeight = started ? group->m_PartyItemWeight : 0;
    s32 heldWeight = started ? group->m_HeldItemWeight : 0;
    s32 noneWeight = started ? group->m_NoItemWeight : 100;
    s32 scale = badges > 0 ? badges + 1 : 1;

    s32 total = scale * partyWeight + noneWeight + scale * heldWeight;
    s32 roll = 0;
    if (total != 0) {
        std::uniform_int_distribution<s32> dist(0, (total < 0 ? -total : total) - 1);
        roll = dist(math::g_RandomEngine);
    }
    roll -= scale * heldWeight;

    s32 drop = roll < scale * partyWeight ? DROP_PARTY_ITEM : DROP_NONE;
    if (roll < 0) {
        drop = DROP_HELD_ITEM;
    }

    set->m_SetItems[1] = "ITEM_NULL";
    if (drop == DROP_HELD_ITEM) {
        // TODO: for each of the group's units (the count at +0x24 of the group, which the header
        // takes for m_ExpRate; FIXME), the unit kind's item table (looked up by the unit's kind
        // name at BattleSetUnit +0x38 in the hash map at 0x7102573c90, its +0x18) is walked up to
        // its "ITEM_NULL" entry, skipping the items m_PossessionItemSub of that slot already
        // holds, summing the entries' weights (+0xc); a weighted pick then fills m_SetItems[1].
    } else if (drop == DROP_PARTY_ITEM) {
        // TODO: one of the items the party members had (m_PossessionItem compared with
        // m_PossessionItemSub, the entries that differ and are not "ITEM_NULL") is picked at
        // random into m_SetItems[1].
    }
}

}  // namespace btl
}  // namespace wld
