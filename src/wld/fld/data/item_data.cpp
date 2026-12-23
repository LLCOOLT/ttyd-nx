// The index of the field item table (wld::fld::data::s_Data) and its lookups.

#include "wld/fld/data/item_data.h"

#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace data {

namespace {

const u32 ITEM_FIND_CAPACITY = 0x200;

typedef snd::fnd::StringFind<const item::ItemData> ItemFind;

// The table as the item resource exports it.
inline const item::ItemData* Table() {
    return static_cast<const item::ItemData*>(
        g_Wld->m_ItemData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
}

}  // namespace

// The static initialiser (0x7100401090) makes the index with room for every item and registers
// its destructor.
ItemFind g_ItemFind(ITEM_FIND_CAPACITY);

// 0x71003ffe70
void SetupData() {
    for (s32 i = 0; i < g_ItemFind.m_Capacity; i++) {
        ItemFind::SearchData& entry = g_ItemFind.m_SearchData[i];
        entry.m_Hash = 0;
        entry.m_Name = nullptr;
        entry.m_Data = nullptr;
        entry.m_Info = nullptr;
        g_ItemFind.m_Sorted[i] = nullptr;
    }
    g_ItemFind.m_Count = 0;
    const item::ItemData* table = Table();
    if (table != nullptr && table->id != nullptr) {
        s64 count = 0;
        do {
            count++;
        } while (table[count].id != nullptr);
        for (s32 i = 0; i < count; i++) {
            const item::ItemData* data = GetItemData(i);
            const char* id = data->id;
            ItemFind::SearchData& entry = g_ItemFind.m_SearchData[g_ItemFind.m_Count];
            entry.m_Name = id;
            entry.m_Hash = snd::fnd::CalcCrc32(id, 0);
            entry.m_Data = data;
            entry.m_Info = nullptr;
            g_ItemFind.m_Sorted[g_ItemFind.m_Count] = &g_ItemFind.m_SearchData[g_ItemFind.m_Count];
            g_ItemFind.m_Count++;
        }
    }
    if (g_ItemFind.m_Sorted != nullptr) {
        g_ItemFind.Sort();
    }
}

// 0x71003ffff0
const item::ItemData* GetItemTable() {
    return Table();
}

// 0x7100400030
const item::ItemData* GetItemData(s32 index) {
    const item::ItemData* table = Table();
    return table != nullptr ? &table[index] : nullptr;
}

// 0x7100400090
const item::ItemData* GetItemData(const char* id) {
    return g_ItemFind.Get(id);
}

// The place of the item called `id` in the index; -1 as a u32 for a name the table does not have. The callers that
// have the search inline merge the two results at 64 bits.
static inline size_t FindItemIndex(const char* id) {
    if (g_ItemFind.m_Sorted == nullptr) {
        return static_cast<u32>(-1);
    }
    u32 hash = snd::fnd::CalcCrc32(id, 0);
    ItemFind::SearchData** found = ItemFind::Search(g_ItemFind.m_Sorted, g_ItemFind.m_Count, hash, id, 0);
    if (found == nullptr) {
        return static_cast<u32>(-1);
    }
    const char* base = reinterpret_cast<const char*>(g_ItemFind.m_SearchData);
    const char* entry = reinterpret_cast<const char*>(*found);
    return static_cast<size_t>(entry - base) / sizeof(ItemFind::SearchData);
}

// 0x7100400100
s32 GetItemIndex(const char* id) {
    return static_cast<s32>(FindItemIndex(id));
}

// FAKE: a second copy of GetItemIndex: inlined into badgeshop::GetSpecialZaikoCount, where main
// merges the two results at 32 bits.
s32 GetItemIndexNarrow(const char* id) {
    if (g_ItemFind.m_Sorted == nullptr) {
        return -1;
    }
    u32 hash = snd::fnd::CalcCrc32(id, 0);
    ItemFind::SearchData** found = ItemFind::Search(g_ItemFind.m_Sorted, g_ItemFind.m_Count, hash, id, 0);
    if (found == nullptr) {
        return -1;
    }
    const char* base = reinterpret_cast<const char*>(g_ItemFind.m_SearchData);
    const char* entry = reinterpret_cast<const char*>(*found);
    return static_cast<s32>(static_cast<u64>(entry - base) / sizeof(ItemFind::SearchData));
}

// 0x7100400180
const char* GetItemName(s32 index) {
    return GetItemData(index)->id;
}

}  // namespace data
}  // namespace fld
}  // namespace wld
