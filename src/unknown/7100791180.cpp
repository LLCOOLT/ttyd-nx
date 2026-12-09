// What a battle drops: the coins for Mario's HP and FP and the item (the file name is not known).

#include <cstring>
#include <random>
#include "as/string.h"
#include "math/random.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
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

struct BtlUnitItemEntry {
    const char* m_Item;
    u32 m_Unk08;
    s32 m_Weight;
};

static const char* const s_ItemDeruTables[4] = {
    "battle_item_item_deru_bti_0",
    "battle_item_item_deru_bti_1",
    "battle_item_item_deru_bti_2",
    "battle_item_item_deru_bti_3",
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

    set->m_SetItem1 = "ITEM_NULL";
    if (drop == DROP_HELD_ITEM) {
        s32 unitCount = group->m_ExpRate;
        const BattleSetUnit* units = group->m_Units;
        for (s32 i = 0; i < unitCount; i++) {
            const char* kind = *reinterpret_cast<const char* const*>(reinterpret_cast<const u8*>(&units[i]) + 0x38);
            if (kind == nullptr || data::g_UnitItemListTable.m_Sorted == nullptr) {
                continue;
            }
            snd::fnd::StringFind<data::BtlUnitItemList>::SearchData** found =
                data::g_UnitItemListTable.SearchHash(kind, snd::fnd::CalcCrc32(kind, 0));
            if (found == nullptr) {
                continue;
            }
            const BtlUnitItemEntry* items = reinterpret_cast<const BtlUnitItemEntry*>((*found)->m_Data);
            if (items == nullptr) {
                continue;
            }
            s32 weightSum = 0;
            for (const BtlUnitItemEntry* entry = items;
                 entry->m_Weight > 0 || std::strcmp(entry->m_Item, "ITEM_NULL") != 0; entry++) {
                if (set->m_PossessionItemSub[i] != "ITEM_NULL" &&
                    set->m_PossessionItemSub[i] == std::string(entry->m_Item)) {
                    continue;
                }
                weightSum += entry->m_Weight;
            }
            if (weightSum <= 0) {
                continue;
            }
            std::uniform_int_distribution<s32> itemDist(0, weightSum - 1);
            s32 pick = itemDist(math::g_RandomEngine);
            for (const BtlUnitItemEntry* entry = items;; entry++) {
                if (set->m_PossessionItemSub[i] != "ITEM_NULL" &&
                    set->m_PossessionItemSub[i] == std::string(entry->m_Item)) {
                    continue;
                }
                pick -= entry->m_Weight;
                if (pick < 0) {
                    set->m_SetItem1 = entry->m_Item;
                    break;
                }
            }
            if (set->m_SetItem1 != "ITEM_NULL") {
                break;
            }
        }
    } else if (drop == DROP_PARTY_ITEM) {
        s32 count = 0;
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 8; i++) {
            if (std::strcmp(set->m_PossessionItem[i].c_str(), "ITEM_NULL") != 0 && set->m_PossessionItemSub[i] == "ITEM_NULL") {
                count++;
            }
        }
        if (count > 0) {
            std::uniform_int_distribution<s32> itemDist(0, count - 1);
            s32 pick = itemDist(math::g_RandomEngine);
            #pragma clang loop unroll(full)
            for (s32 i = 0; i < 8; i++) {
                if (std::strcmp(set->m_PossessionItem[i].c_str(), "ITEM_NULL") != 0 && set->m_PossessionItemSub[i] == "ITEM_NULL") {
                    if (--pick < 0) {
                        set->m_SetItem1 = set->m_PossessionItem[i];
                        break;
                    }
                }
            }
        }
    }
    if (set->m_SetItem1 == "ITEM_NULL") {
        s32 deruBadges = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_ITEM_DERU") {
                deruBadges++;
            }
        }
        if (deruBadges > 0) {
            const BtlUnitItemEntry* items = nullptr;
            if (data::g_UnitItemListTable.m_Sorted != nullptr) {
                const char* tableName = s_ItemDeruTables[pouch::g_PouchData->batStageSet];
                snd::fnd::StringFind<data::BtlUnitItemList>::SearchData** found =
                    data::g_UnitItemListTable.SearchHash(tableName, snd::fnd::CalcCrc32(tableName, 0));
                if (found != nullptr) {
                    items = reinterpret_cast<const BtlUnitItemEntry*>((*found)->m_Data);
                }
            }
            s32 weightSum = 0;
            for (const BtlUnitItemEntry* entry = items;
                 entry->m_Weight > 0 || std::strcmp(entry->m_Item, "ITEM_NULL") != 0; entry++) {
                weightSum += entry->m_Weight;
            }
            if (weightSum > 0) {
                std::uniform_int_distribution<s32> itemDist(0, weightSum - 1);
                s32 pick = itemDist(math::g_RandomEngine);
                for (const BtlUnitItemEntry* entry = items;; entry++) {
                    pick -= entry->m_Weight;
                    if (pick < 0) {
                        set->m_SetItem1 = entry->m_Item;
                        break;
                    }
                }
            }
        }
    }
}

}  // namespace btl
}  // namespace wld
