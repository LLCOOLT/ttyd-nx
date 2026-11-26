#pragma once

// The item data the item natives look up by item id (the records of the game's item table;
// the lookup is at 0x710055b420, not decompiled yet). Only what the natives use is mapped.

#include "as/string.h"
#include "types.h"

namespace wld {
namespace fld {
namespace item {

// ItemData::kind (the script's item::ITEM_KIND_* constants): the important things, the items that
// can be used, and the badges.
const s32 ITEM_KIND_NONE = 0;
const s32 ITEM_KIND_KEY_NORMAL = 1;
const s32 ITEM_KIND_KEY_KEY = 2;
const s32 ITEM_KIND_KEY_STAGE = 3;
const s32 ITEM_KIND_KEY_STARSTONE = 4;
const s32 ITEM_KIND_USE_NORMAL = 5;
const s32 ITEM_KIND_USE_ATTACK = 6;
const s32 ITEM_KIND_USE_DEFENCE = 7;
const s32 ITEM_KIND_USE_SUPPORT = 8;
const s32 ITEM_KIND_USE_RECOVERY = 9;
const s32 ITEM_KIND_USE_OTHER = 10;
const s32 ITEM_KIND_USE_COOK = 11;
const s32 ITEM_KIND_TRASH = 12;
const s32 ITEM_KIND_BADGE_JUMP = 13;
const s32 ITEM_KIND_BADGE_HAMMER = 14;
const s32 ITEM_KIND_BADGE_COMMAND = 15;
const s32 ITEM_KIND_BADGE_PARAM = 16;
const s32 ITEM_KIND_BADGE_STATUS = 17;
const s32 ITEM_KIND_BADGE_OTHER = 18;
const s32 ITEM_KIND_IMMEDIATELY = 19;

struct ItemData {
    const char* id;  // the item's name, as the pouch keeps it
    u8 pad_8[0x10 - 0x8];
    s32 kind;               // 0x10 (item::ITEM_KIND_*; item::GetItemKind)
    u8 pad_14[0x28 - 0x14];
    const char* labelName;  // 0x28 (item::GetLabelName)
    const char* contentsLabel;  // 0x30 (item::GetContentsLabel)
    const char* monosiriLabel;  // 0x38 (item::GetMonosiriLabel)
    s16 kindOrder;          // 0x40: the pause menu sorts by it ("msg_menu_sort_kind")
    u16 price;              // 0x42 (item::GetPrice, GetMontePrice)
    u8 pad_44[0x4a - 0x44];
    bool statField;         // 0x4a (item::IsStatField)
    bool statBattle;        // 0x4b (item::IsStatBattle)
    u8 pad_4c[0x4d - 0x4c];
    s8 needBp;              // 0x4d (item::GetNeedBP)
    u8 pad_4e[0xa0 - 0x4e];
};
static_assert(sizeof(ItemData) == 0xa0, "ItemData layout");

// The data of the item called `id`, or null.
const ItemData* GetData(const char* id);
// Marks the item `id` collected (0x7100559fb0; not decompiled yet).
void SetCollected(const as::string& id);
// The name of the save flag that records the item `id` collected (0x7100559e70; not decompiled yet).
std::string GetCollectedFlag(const as::string& id);

// An item lot: an entry of the table the field data module exports as "wld::fld::data::s_data"
// (0x60 bytes each, ended by a null name; the class name is not known).
struct ItemLotData {
    const char* name;
    s32 count;  // 0x8 (item::GetItemLotCount)
    u8 pad_c[0x60 - 0xc];
};

}  // namespace item
}  // namespace fld
}  // namespace wld
