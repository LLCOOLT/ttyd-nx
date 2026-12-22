#pragma once

// The badge shops' stock: what each seller has, two bits per badge, in pouch::BadgeShopWork.
// FIXME: src/script/badgeshop.cpp defines the same Data, ItemKey and GetKind itself; it should
// include this header instead.

#include <stdint.h>

#include "pouch/pouch.h"
#include "types.h"

namespace badgeshop {

// The badges on sale, as the shop's code keeps them: two bits per badge (512 of them), four to a
// byte, in tables of 0x80 bytes.
// FIXME: this is pouch::BadgeShopWork (PouchData::badgeShopWork) seen through g_Data.
struct Data {
    u8 specialKinds[0x80];      // 0x00: the special badges (badgeshop.cpp's copy calls it pad_0)
    u8 throwKinds[0x80];        // 0x80: the thrown items on sale and how many of each
    u8 starmaniacKinds[0x80];   // 0x100
    u8 bottakuruZaiko[0x80];    // 0x180
    u8 bunnyTeresaKinds[0x80];  // 0x200
    pouch::BadgeBargain bargainItems[pouch::BADGE_SHOP_TABLE_COUNT];  // 0x280
    // The special badges in stock (BadgeShopWork::badgeSpecialSu); GetBargainKind compares with it.
    s32 bargainKindNum;         // 0x480
    // The thrown badges in stock (BadgeShopWork::badgeThrowSu).
    s32 throwKindNum;           // 0x484
};

// The shop's data while it runs (0x7102607ed8; Init points it at the pouch's).
extern Data* g_Data;

// The two bits of badge `index` in `bits`.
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

// Sets the two bits of badge `index` in `bits` to `kind`.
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

// An item as the badge stock functions take it: its id, with the value tag of a string, or its
// index in the item table.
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

// Clears the stock and fills each seller's from its shop table (0x71009b6ee0; PouchData::initGame).
void Init();
// Adds `add` (to at most KIND_MAX) to the count of `item` in `bits` and returns the new count
// (0x71009b7610; the thrown items' table when the field is left).
s16 AddCount(u8* bits, const ItemKey& item, s32 add);
// The restocks Setup runs once the pouch asks for them: the special badges of the cleared stages
// and the bargains (0x71009b7770), and the Bottakuru's four goods (0x71009b92a0).
void UpdateSpecialTable();
void UpdateBottakuruTable();
// The Bunny Teresa's goods for the casino cards Mario has (0x71009b99e0).
void TeresaBadgeItemListInit();
// The stock changes of each seller (0x71009ba220 onward).
void ThrowInc(const ItemKey& item);
// ThrowInc for the item called `id`. FAKE: defined in src/script/muj_10.cpp, so that the key
// on the caller's stack appears only when link-time optimisation inlines it (Item::~Item keeps
// its closing tail call).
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
// How many kinds the Bottakuru (the badge seller of Rogueport) has (0x71009bb4d0).
s32 GetBottakuruKinds();
// The two bits of badge `index` in `bits`. FAKE: defined in src/script/muj_10.cpp, so that
// OpenSelectWindow gets it from link-time inlining (docs/FAKES.md).
s32 GetKindAt(const u8* bits, s32 index);
// The price of badge `item` at the Bunny Teresa's: the first of his tables that has it gives it, else
// it is two thirds of the item's own price, rounded up. FAKE: defined in src/script/muj_10.cpp, so
// that OpenSelectWindow gets it from link-time inlining (docs/FAKES.md).
s32 GetBteresaPrice(s32 item);
// How many of the special badge `item` are in stock (0x71009bb5b0).
s32 GetSpecialZaikoCount(const ItemKey& item);

}  // namespace badgeshop
