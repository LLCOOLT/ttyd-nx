#pragma once

// The item data the item natives look up by item id (the records of the game's item table;
// the lookup is at 0x710055b420, not decompiled yet). Only what the natives use is mapped.

#include "types.h"

namespace wld {
namespace fld {
namespace item {

struct ItemData {
    const char* id;  // the item's name, as the pouch keeps it
    u8 pad_8[0x28 - 0x8];
    const char* labelName;  // 0x28 (item::GetLabelName)
    u8 pad_30[0x40 - 0x30];
    s16 kindOrder;          // 0x40: the pause menu sorts by it ("msg_menu_sort_kind")
    u16 price;              // 0x42 (item::GetPrice, GetMontePrice)
    u8 pad_44[0x4a - 0x44];
    bool statField;         // 0x4a (item::IsStatField)
    u8 pad_4b[0x4d - 0x4b];
    s8 needBp;              // 0x4d (item::GetNeedBP)
    u8 pad_4e[0xa0 - 0x4e];
};
static_assert(sizeof(ItemData) == 0xa0, "ItemData layout");

// The data of the item called `id`, or null.
const ItemData* GetData(const char* id);

}  // namespace item
}  // namespace fld
}  // namespace wld
