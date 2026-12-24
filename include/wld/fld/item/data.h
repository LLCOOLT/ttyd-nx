#pragma once

// The item data the item natives look up by item id: the records of the game's item table.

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
const s32 ITEM_KIND_ICON = 20;  // no script name; its type is ITEM_TYPE_ICON

// The types the kinds are put together in (the script's item::ItemType_*; GetItemType, Manager::getAction).
const s32 ITEM_TYPE_NONE = 0;
const s32 ITEM_TYPE_IMMEDIATELY = 1;
const s32 ITEM_TYPE_ICON = 2;
const s32 ITEM_TYPE_POUCH = 3;
const s32 ITEM_TYPE_KEY_ITEM = 4;
const s32 ITEM_TYPE_BADGE = 5;
const s32 ITEM_TYPE_TRASH = 6;

}  // namespace item

namespace data {

/** A record of the item table (RTTI wld::fld::data::ItemData). */
struct ItemData {
    const char* id;  // the item's name, as the pouch keeps it
    u8 pad_8[0x10 - 0x8];
    s32 kind;               // 0x10 (item::ITEM_KIND_*; item::GetItemKind)
    u8 pad_14[0x18 - 0x14];
    // The entry of the map data's s_modelItem the item is shown with (Action::setupModel); a key
    // item is held under it (KeyItemAction::isHeld).
    const char* model;      // 0x18
    const char* icon;       // 0x20: its icon ("ICON_ID_*"), or null

    const char* labelName;  // 0x28 (item::GetLabelName)
    const char* contentsLabel;  // 0x30 (item::GetContentsLabel)
    const char* monosiriLabel;  // 0x38 (item::GetMonosiriLabel)
    s16 kindOrder;          // 0x40: the pause menu sorts by it ("msg_menu_sort_kind")
    u16 price;              // 0x42 (item::GetPrice, GetMontePrice)
    u16 bargainPrice;       // 0x44: the badge shop's price (badgeshop::GetSelectValue)
    u16 starPiecePrice;     // 0x46: the price in star pieces (shop::GetNamePricestarBp)
    union {
        // With statField: nonzero gives the get notices' key star look 1, zero look 6.
        // Unknown: what the value means otherwise.
        s16 fieldUse;       // 0x48
        // The price in shop points (shop::GetNamePrice; ArrangeDatabase swaps in the shop's).
        u16 tradePrice;
    };
    bool statField;         // 0x4a (item::IsStatField)
    bool statBattle;        // 0x4b (item::IsStatBattle)
    // Taken out of the pouch when a battle uses it (btl::unit ConsumeItem).
    bool consumable;        // 0x4c
    s8 needBp;             // 0x4d (item::GetNeedBP)
    // The HP and FP the item restores, as its message shows them (fld::data::GetMessageValue).
    u8 hpGain;              // 0x4e
    u8 fpGain;              // 0x4f
    u8 spGain;              // 0x50: the star power it restores (btl::GetItemRecoverParam)
    u8 pad_51[0x58 - 0x51];
    const char* weapon;     // 0x58: the battle weapon the item uses, or null
    const char* getSE;      // 0x60: the sound of getting it (Item::playGetEffect)
    const char* useSE;      // 0x68: the sound of using it from the menu (ui::hud::UseItem)
    const char* getEffect;  // 0x70: the effect of getting it, unless the item names its own
    // The effect a battle item of it shows (btl::item::state::Init), and the sound of its
    // bounces (btl::item::state::Bound).
    const char* btlEffect;  // 0x78
    const char* boundSE;    // 0x80
    const char* initFunc;   // 0x88: the init function run in Item::setup
    const char* getEvent;   // 0x90: the get event a new item takes (Item::setup)
    u8 pad_98[0xa0 - 0x98];
};
static_assert(sizeof(ItemData) == 0xa0, "ItemData layout");

}  // namespace data

namespace item {

using data::ItemData;

/** The data of the item called `id`, or null. */
const ItemData* GetData(const char* id);
/** Marks the item `id` collected: whether it was not before. */
bool SetCollected(const as::string& id);
/** Whether the item `id` was collected. */
bool IsCollected(const as::string& id);
/** The name of the save flag that records the item `id` collected, "SysItem_<id>_Collected". */
std::string GetCollectedFlag(const as::string& id);
/** The type (ITEM_TYPE_*) of the item with the data `data`, and of the item called `id`. */
s32 GetItemType(const ItemData* data);
s32 GetType(const char* id);
/**
 * The save flag of a map's placed item: "GSWF_" plus the map's name in capitals, "_$$ITEM_" and the item's
 * name.
 */
std::string MakeDisposGetFlag(const std::string& map, const std::string& name);

/**
 * An item lot: an entry of the table the field data module exports as "wld::fld::data::s_data" (0x60 bytes
 * each, ended by a null name).
 */
struct ItemLotData {
    /** An item the lot can give and its chance. */
    struct Entry {
        const char* itemId;
        u32 weight;  // 0x8: its share of totalWeight
        f32 rate;    // 0xc: item::GetItemTable passes it on
    };

    const char* name;
    s32 count;  // 0x8 (item::GetItemLotCount)
    u8 pad_c[0x10 - 0xc];
    Entry entries[4];  // 0x10
    u32 entryNum;      // 0x50
    // The sum of the weights; 0 when the entries are picked by index instead.
    u32 totalWeight;   // 0x54
    // The first fixedNum entries are picked by index, never by weight.
    s32 fixedNum;      // 0x58
    u8 pad_5c[0x60 - 0x5c];
};
static_assert(sizeof(ItemLotData) == 0x60, "ItemLotData layout");
static_assert(offsetof(ItemLotData, fixedNum) == 0x58, "ItemLotData layout");
static_assert(sizeof(ItemLotData::Entry) == 0x10, "ItemLotData::Entry layout");
static_assert(offsetof(ItemLotData::Entry, rate) == 0xc, "ItemLotData::Entry layout");

}  // namespace item
}  // namespace fld
}  // namespace wld
