#pragma once

// The shops: the script types shop::ShopperInfo, ObjInfo, GoodsInfo and TradeGoodsInfo (reference
// types) and the state of the shop in use (shop::g_ShopWork). Only the members the natives use
// are mapped.

#include <string>
#include <vector>

#include "../add_on/scriptarray/scriptarray.h"
#include "angelscript.h"
#include "as/handle.h"
#include "as/string.h"
#include "types.h"

namespace wld {
namespace fld {
namespace npc {
class Npc;
}  // namespace npc
}  // namespace fld
}  // namespace wld

namespace shop {

/** The shopkeeper (script type shop::ShopperInfo). */
class ShopperInfo {
public:
    ShopperInfo() : m_MsgLabel(nullptr), m_RefCount(0) {}

    /** Adds a reference. */
    void AddRef() { asAtomicInc(m_RefCount); }
    /** Gives a reference up; the object goes with the last one and gives up its messages. */
    void Release() {
        if (asAtomicDec(m_RefCount) == 0) {
            if (m_MsgLabel != nullptr) {
                m_MsgLabel->Release();
            }
            delete this;
        }
    }

    as::string m_Name;
    as::string m_FookEvt;  // the event run when the player takes an item without paying
    as::string m_BuyEvt;   // the event run when an item is bought
    CScriptArray* m_MsgLabel;  // the message of each SHOP_MSG_KIND_*
    s32 m_RefCount;
};

/** A map object that shows one of the goods (script type shop::ObjInfo). */
class ObjInfo {
public:
    ObjInfo() : m_RefCount(0) {}

    /** Adds a reference. */
    void AddRef() { asAtomicInc(m_RefCount); }
    /** Gives a reference up; the object goes with the last one. */
    void Release() {
        if (asAtomicDec(m_RefCount) == 0) {
            delete this;
        }
    }

    as::string m_MapObj;
    s32 m_RefCount;
};

/** One of the goods (script type shop::GoodsInfo). */
class GoodsInfo {
public:
    GoodsInfo() : m_RefCount(0) {}

    /** Adds a reference. */
    void AddRef() { asAtomicInc(m_RefCount); }
    /** Gives a reference up; the object goes with the last one. */
    void Release() {
        if (asAtomicDec(m_RefCount) == 0) {
            delete this;
        }
    }

    as::string m_ItemNo;
    s32 m_SellPrice;
    bool m_SoldOut;
    s32 m_ObjIndex;  // the map object that shows it, or -1
    s32 m_RefCount;
};

/** One of the goods traded for shop points (script type shop::TradeGoodsInfo). */
class TradeGoodsInfo {
public:
    TradeGoodsInfo() : m_RefCount(0) {}

    /** Adds a reference. */
    void AddRef() { asAtomicInc(m_RefCount); }
    /** Gives a reference up; the object goes with the last one. */
    void Release() {
        if (asAtomicDec(m_RefCount) == 0) {
            delete this;
        }
    }

    as::string m_ItemNo;
    s32 m_TradePrice;
    s32 m_OriginalTradePrice;
    s32 m_RefCount;
};

/**
 * One window of a shop's window set: the shops' window tables (one for the badge shop, one for the others) give each
 * a main and a display callback, which get it. Only what the callbacks use is mapped.
 */
struct WinEntry {
    u32 flags;  // 0x00: WIN_ENTRY_CLOSING while it closes
    u8 pad_4[0x40 - 0x4];
    std::string help;  // 0x40: the help text the list window shows
    s32 cursor;        // 0x58: the first row shown
    s32 count;         // 0x5c: the rows of the list
};
static_assert(offsetof(WinEntry, count) == 0x5c, "WinEntry layout");
const u32 WIN_ENTRY_CLOSING = 0x4;

// ShopWork::m_Flags
const u16 SHOP_FLAG_DISPLAY = 0x1;
const u16 SHOP_FLAG_SUB_EVENT = 0x2;  // m_SubEvt runs (name invented)
const u16 SHOP_FLAG_SELECT_MSG = 0x4000;

// ShopWork::m_GoodsFlags: the goods is not on sale (taken, sold out, or a key item the pouch has),
// and it was sold out.
const u16 GOODS_FLAG_GONE = 0x1;
const u16 GOODS_FLAG_SOLD_OUT = 0x2;

/** The state of the shop in use (g_ShopWork). */
struct ShopWork {
    u16 m_Flags;
    std::vector<ObjInfo*> m_Objs;
    std::vector<GoodsInfo> m_Goods;  // from Setup's goods list
    ShopperInfo* m_Shopper;
    std::vector<TradeGoodsInfo> m_TradeGoods;  // traded for shop points
    // GOODS_FLAG_* of each goods (Setup clears them).
    u16 m_GoodsFlags[6];  // 0x58
    s32 m_GoodsCount;
    wld::fld::npc::Npc* m_ShopperNpc = nullptr;
    // The shop's main event (shop::main_evt) and the event it runs.
    as::Handle<as::Context> m_MainEvt;
    as::Handle<as::Context> m_SubEvt;
    // The goods the cursor is on.
    s32 m_CurrentGoods;
    u8 pad_a4[0xac - 0xa4];
    // The shop points the point window shows, eased to the pouch's.
    s32 m_PointShown;  // 0xac
    u8 pad_b0[0xc4 - 0xb0];
    s32 m_Windows[3];
    u8 pad_d0[0x144 - 0xd0];
    s32 m_StandingGoods;  // the goods Mario stands at, -1: none, -2: the sold-out sign
    as::string m_BuyItem;
    // The price units are shown (read as a byte, not a bool: name_disp_all selects it unconverted).
    u8 m_PriceVisible;
    bool m_Mri07;
    // Set by Close before its wait.
    bool m_Closing;  // 0x162
    u8 pad_163[0x168 - 0x163];
};
static_assert(sizeof(ShopWork) == 0x168, "ShopWork layout");
static_assert(offsetof(ShopWork, m_Closing) == 0x162, "ShopWork layout");

/** The shop in use. */
extern ShopWork g_ShopWork;

/** The map the shop was set up in (Setup_core copies the pouch's map name). */
extern char g_ShopMapName[0x10];

/** A reward for shop points. */
struct ShopPointItem {
    s32 m_Point;
    as::string m_ItemId;
};

const s32 SHOP_POINT_ITEM_MAX = 11;

/** The rewards for shop points, ended by point -1. */
extern ShopPointItem g_ShopPointItems[SHOP_POINT_ITEM_MAX];

}  // namespace shop

/** Sets up the shop: Setup and Mri07Setup (`mri07` true) forward here. */
void Setup_core(CScriptArray* objList, const as::string& goodsList, shop::ShopperInfo* shopper,
                const as::string& tradeList, const as::string& houseMobjId, bool mri07);
