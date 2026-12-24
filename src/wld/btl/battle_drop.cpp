// What a battle drops: the coins for Mario's HP and FP and the item.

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

/** The drop table called `name` of the drop data, or null. */
inline const BattleCoinDropRate* FindCoinTable(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file =
        data::g_DropDataRes.get() != nullptr ? data::g_DropDataRes.getAs<res::ResElf>()->m_File : nullptr;
    const data::NamedTable* table = static_cast<const data::NamedTable*>(file->getSymbol("wld::btl::data::s_Data"));
    for (; table->m_Name != nullptr; table++) {
        if (std::strcmp(table->m_Name, name) == 0) {
            return static_cast<const BattleCoinDropRate*>(table->m_Data);
        }
    }
    return nullptr;
}

/** A random number from 0 to 99. */
inline s32 RollPercent() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

/** The coins `rate` drops for `value` of `max`. */
inline void RollCoins(s32& coins, const BattleCoinDropRate* rate, s32 value, s32 max) {
    coins = 0;
    s32 percent = value * 100 / max;
    if (percent > 99) {
        percent = 100;
    }

    for (; rate->m_Percent != 0; rate++) {
        if (percent <= rate->m_Percent) {
            s32 roll = RollPercent();
            s32 rolls = rate->m_Rolls;
            if (roll < rate->m_Chance) {
                for (; rolls != 0; rolls--) {
                    if (RollPercent() < rate->m_RollChance) {
                        coins++;
                    }
                }
            }
            break;
        }
    }
}

/** Which item DecideBattleRewards drops: none, one from an enemy's own drop table, or one an enemy holds. */
enum {
    DROP_NONE = 0,
    DROP_TABLE_ITEM = 1,
    DROP_HELD_ITEM = 2,
};

/** The item tables of the Item Hog badge, one for each stage set (PouchData::batStageSet). */
static const char* const s_ItemDeruTables[4] = {
    "battle_item_item_deru_bti_0",
    "battle_item_item_deru_bti_1",
    "battle_item_item_deru_bti_2",
    "battle_item_item_deru_bti_3",
};

/** Drops the `pick`th of the items the enemies hold and nobody took from them. */
inline void SetPartyItem(BattleSetData* set, s32 pick) {
    for (s32 i = 0; i < 8; i++) {
        const char* name = set->m_PossessionItem[i].c_str();
        if (std::strcmp(name, "ITEM_NULL") != 0 && set->m_PossessionItemSub[i] == "ITEM_NULL") {
            if (--pick < 0) {
                set->m_SetItem1 = name;
                return;
            }
        }
    }
    set->m_SetItem1 = "ITEM_NULL";
}

}  // namespace

/**
 * Rolls what the battle `info` sets up drops: the coins for Mario's HP and FP and the item
 * (BattleSetData::m_HpCoin, m_FpCoin, m_SetItem1).
 */
void DecideBattleRewards(FieldBattleInfo* info) {
    BattleSetData* set = info->m_SetData;
    const BattleSetGroup* group = set->m_Group;
    const BattleCoinDropRate* hpTable = FindCoinTable(group->m_HpCoinTable);
    const BattleCoinDropRate* fpTable = FindCoinTable(group->m_FpCoinTable);

    unit::BTLUNIT* mario = g_BattleWork->getMario();
    RollCoins(set->m_HpCoin, hpTable, mario->m_Hp, mario->m_MaxHp);
    // FAKE: a second name for the same pointer; it keeps the reads below out of getMario's search.
    unit::BTLUNIT* mario2 = mario;
    RollCoins(set->m_FpCoin, fpTable, mario2->m_Fp, mario2->m_MaxFp);

    // The item weights only count once the story is past "STG0_16".
    s32 heldItemWeight = group->m_HeldItemWeight;
    s32 randomItemWeight = group->m_RandomItemWeight;
    s32 noItemWeight = group->m_NoItemWeight;
    // FAKE: a pointer that is never set, as the original passes no object. CompareNo does not use its own.
    const pouch::GswEvent* event;
    // Up to STG0_16 (CompareNo gives -1 or 0) there are no items.
    bool early = static_cast<u32>(event->CompareNo(as::string("STG0_16").c_str()) + 1) < 2;
    s32 heldWeight = early ? 0 : heldItemWeight;
    s32 randomWeight = early ? 0 : randomItemWeight;
    s32 noneWeight = early ? 100 : noItemWeight;
    s32 badges = pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_ITEM_DERU");
    s32 scale = badges > 0 ? badges + 1 : 1;

    s32 total = scale * heldWeight + noneWeight + scale * randomWeight;
    s32 roll = 0;
    if (total != 0) {
        std::uniform_int_distribution<s32> dist(0, (total < 0 ? -total : total) - 1);
        roll = dist(math::g_RandomEngine);
    }
    roll -= scale * randomWeight;

    s32 drop = roll < scale * heldWeight ? DROP_HELD_ITEM : DROP_NONE;
    if (roll < 0) {
        drop = DROP_TABLE_ITEM;
    }

    set->m_SetItem1 = "ITEM_NULL";
    switch (drop) {
    case DROP_TABLE_ITEM: {
        s32 unitCount = group->m_UnitNum;
        const BattleSetUnit* unit = group->m_Units;
        set->m_SetItem1 = "ITEM_NULL";
        for (s32 i = 0; i < unitCount; i++, unit++) {
            const data::BtlUnitItemList* items = data::g_UnitItemListTable.Find(unit->m_ItemDropTable);
            if (items == nullptr) {
                continue;
            }
            s32 weightSum = 0;
            for (const data::BtlUnitItemList* entry = items;
                 entry->dropWeight > 0 || std::strcmp(entry->itemName, "ITEM_NULL") != 0; entry++) {
                if (set->m_PossessionItemSub[i] == "ITEM_NULL" ||
                    std::string(entry->itemName) != set->m_PossessionItemSub[i]) {
                    weightSum += entry->dropWeight;
                }
            }
            if (weightSum <= 0) {
                continue;
            }
            s32 pick = std::uniform_int_distribution<s32>(0, weightSum - 1)(math::g_RandomEngine);
            for (const data::BtlUnitItemList* entry = items;; entry++) {
                if (set->m_PossessionItemSub[i] == "ITEM_NULL" ||
                    std::string(entry->itemName) != set->m_PossessionItemSub[i]) {
                    pick -= entry->dropWeight;
                    if (pick < 0) {
                        set->m_SetItem1 = entry->itemName;
                        break;
                    }
                }
            }
            if (set->m_SetItem1 != "ITEM_NULL") {
                break;
            }
        }
        break;
    }
    case DROP_HELD_ITEM: {
        s32 count = 0;
        for (s32 i = 0; i < 8; i++) {
            if (std::strcmp(set->m_PossessionItem[i].c_str(), "ITEM_NULL") != 0 && set->m_PossessionItemSub[i] == "ITEM_NULL") {
                count++;
            }
        }
        if (count > 0) {
            std::uniform_int_distribution<s32> itemDist(0, count - 1);
            s32 pick = itemDist(math::g_RandomEngine);
            SetPartyItem(set, pick);
        }
        break;
    }
    }
    if (set->m_SetItem1 == "ITEM_NULL") {
        s32 deruBadges = pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_ITEM_DERU");
        if (deruBadges > 0) {
            const data::BtlUnitItemList* items =
                data::g_UnitItemListTable.Get(s_ItemDeruTables[pouch::g_PouchData->batStageSet]);
            s32 weightSum = 0;
            for (const data::BtlUnitItemList* entry = items;
                 entry->dropWeight > 0 || std::strcmp(entry->itemName, "ITEM_NULL") != 0; entry++) {
                weightSum += entry->dropWeight;
            }
            if (weightSum <= 0) {
                return;
            }
            std::uniform_int_distribution<s32> itemDist(0, weightSum - 1);
            s32 pick = itemDist(math::g_RandomEngine);
            for (const data::BtlUnitItemList* entry = items;; entry++) {
                pick -= entry->dropWeight;
                if (pick < 0) {
                    set->m_SetItem1 = entry->itemName;
                    break;
                }
            }
        }
    }
}

}  // namespace btl
}  // namespace wld
