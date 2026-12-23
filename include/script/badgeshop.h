#pragma once

// The badge shops' stock: what each seller has, two bits per badge, in pouch::BadgeShopWork.

#include <stdint.h>

#include "pouch/pouch.h"
#include "types.h"

namespace badgeshop {

// The stock while the game runs (Init points it at the pouch's): tables with two bits per badge, four badges to
// a byte. badgeTableBargain holds badgeSpecialSu special badges, then badgeThrowSu thrown items.
extern pouch::BadgeShopWork* g_Data;

/** The two bits of badge `index` in `bits`. */
inline s32 GetKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    u16 mask;
    s32 shift;
    switch (slot) {
    case 0:
        mask = 0x3;
        shift = 0;
        break;
    case 1:
        mask = 0xc;
        shift = 2;
        break;
    case 2:
        mask = 0x30;
        shift = 4;
        break;
    case 3:
        mask = 0xc0;
        shift = 6;
        break;
    default:
        __builtin_unreachable();
    }
    return (bits[(s16)index / 4] & mask) >> shift;
}

/** Sets the two bits of badge `index` in `bits` to `kind`. */
inline void SetKind(u8* bits, s32 index, s32 kind) {
    s32 slot = index & 3;
    u16 mask;
    s32 shift;
    switch (slot) {
    case 0:
        mask = 0x3;
        shift = 0;
        break;
    case 1:
        mask = 0xc;
        shift = 2;
        break;
    case 2:
        mask = 0x30;
        shift = 4;
        break;
    case 3:
        mask = 0xc0;
        shift = 6;
        break;
    default:
        __builtin_unreachable();
    }
    u8& byte = bits[(s16)index / 4];
    byte = (byte & ~mask) + (kind << shift);
}

/**
 * An item as the badge stock functions take it: its id, with the value tag of a string, or its index in the
 * item table.
 */
struct ItemKey {
    s32 type;  // ITEM_KEY_STRING, ITEM_KEY_INDEX
    const char* id;
};
const s32 ITEM_KEY_STRING = -260000000;
const s32 ITEM_KEY_INDEX = -10000000;
// Also a name (the script work's pointer kind).
const s32 ITEM_KEY_POINTER = -270000000;

// The most of one badge a seller keeps.
const s32 KIND_MAX = 3;

/** Clears the stock and fills each seller's from its shop table (PouchData::initGame). */
void Init();
/**
 * Adds `add` to the count of `item` in `bits`, kept between 0 and KIND_MAX, and returns the new count. The
 * thrown items' table uses it when the field is left.
 */
s16 AddCount(u8* bits, const ItemKey& item, s32 add);
/**
 * The restocks Setup runs once the pouch asks for them: the special badges of the cleared stages and the
 * bargains, and the Bottakuru's four goods.
 */
void UpdateSpecialTable();
void UpdateBottakuruTable();
/** The Bunny Teresa's goods for the casino cards Mario has. */
void TeresaBadgeItemListInit();
/** The stock changes of each seller: one more or one less of `item`. */
void ThrowInc(const ItemKey& item);
/** ThrowInc for the item called `id`. */
// FAKE: defined in src/script/muj_10.cpp, so that the key on the caller's stack appears only when
// link-time optimisation inlines it (Item::~Item keeps its closing tail call).
void ThrowIncByName(const char* id);
void ThrowDec(const ItemKey& item);
void SpecialInc(const ItemKey& item);
void SpecialDec(const ItemKey& item);
void StarmaniacInc(const ItemKey& item);
void StarmaniacDec(const ItemKey& item);
void BottakuruInc(const ItemKey& item);
void BottakuruDec(const ItemKey& item);
void BunnyTeresaInc(const ItemKey& item);
void BunnyTeresaDec(const ItemKey& item);
/** How many kinds the Bottakuru (the badge seller of Rogueport) has. */
s32 GetBottakuruKinds();
/** The two bits of badge `index` in `bits`. */
// FAKE: defined in src/script/muj_10.cpp, so that OpenSelectWindow gets it from link-time inlining.
s32 GetKindAt(const u8* bits, s32 index);
/**
 * The price of badge `item` at the Bunny Teresa's: the first of his tables that has it gives it, else it is
 * two thirds of the item's own price, rounded up.
 */
// FAKE: defined in src/script/muj_10.cpp, so that OpenSelectWindow gets it from link-time inlining.
s32 GetBteresaPrice(s32 item);
/** How many of the special badge `item` are in stock. */
s32 GetSpecialZaikoCount(const ItemKey& item);

}  // namespace badgeshop
