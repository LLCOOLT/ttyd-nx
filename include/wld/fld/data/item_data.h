#pragma once

// The item table of the field data ("wld::fld::data::s_Data" in
// contents:/data/character/data_character_item.elf, ended by a null id) and the index that finds
// its records by id (unit wld/fld/data/item_data).

#include "snd/fnd/string_find.h"
#include "types.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace fld {
namespace data {

// The index of the item table by id (0x7102554c58; 0x200 entries, built by SetupData).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<const item::ItemData> g_ItemFind;

// Indexes the item table after wld::Manager::loadData (0x71003ffe70).
void SetupData();
// The item table, or null when it is not loaded (0x71003ffff0).
const item::ItemData* GetItemTable();
// The item at `index` of the table (0x7100400030).
const item::ItemData* GetItemData(s32 index);
// The item called `id`, or null (0x7100400090).
const item::ItemData* GetItemData(const char* id);
// The index of the item called `id` in the table, or -1 (0x7100400100).
s32 GetItemIndex(const char* id);
// The same, with the search result kept at 32 bits.
// FAKE: see src/wld/fld/data/item_data.cpp.
s32 GetItemIndexNarrow(const char* id);
// The id of the item at `index` (0x7100400180).
const char* GetItemName(s32 index);

}  // namespace data
}  // namespace fld
}  // namespace wld
