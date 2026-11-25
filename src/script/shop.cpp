// The script namespace `shop`: the shops (shop::g_ShopWork) and their script types.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "shop/constants.h"
#include "shop/shop.h"
#include "ui/layer.h"
#include "wld/fld/item/item.h"
#include "ui/manager.h"

#define HIDDEN __attribute__((visibility("hidden")))

using shop::GoodsInfo;
using shop::ObjInfo;
using shop::ShopperInfo;
using shop::TradeGoodsInfo;

namespace shop {

// FAKE: hidden declarations with `direct` stand-ins, as for the natives (not decompiled yet).
// Shows or hides the price of the goods (Unit_Price; 0x7100683f10).
HIDDEN void DispUnitPrice(bool show);
// Update the shop's three info panels: the goods and its stock (Lct_Info_Shop_01; 0x7100682810),
// the items carried (Lct_Info_Shop_02; 0x7100681250) and the deposit (Lct_Info_Shop_03;
// 0x7100683c10).
HIDDEN void UpdateShopInfo1();
HIDDEN void UpdateShopInfo2();
HIDDEN void UpdateShopInfo3();

}  // namespace shop

namespace shop {

ShopWork g_ShopWork;

ShopPointItem g_ShopPointItems[SHOP_POINT_ITEM_MAX] = {
    {10, "ITEM_USE_KINOKO"},
    {20, "ITEM_USE_KOORINO_IBUKI"},
    {30, "ITEM_USE_SUPER_KINOKO"},
    {50, "ITEM_USE_KAMINARI_DOKKAN"},
    {70, "ITEM_USE_KIRAKIRA_OTOSHI"},
    {100, "ITEM_USE_GOLD_INGOT"},
    {150, "ITEM_USE_KINKYUU_KINOKO"},
    {200, "ITEM_USE_ULTRA_KINOKO"},
    {250, "ITEM_USE_ROYAL_JELLY"},
    {300, "ITEM_USE_GOLD_INGOT3"},
    {-1, ""},
};

void ShopperInfo::AddRef() {
    asAtomicInc(m_RefCount);
}

void ShopperInfo::Release() {
    if (asAtomicDec(m_RefCount) == 0) {
        if (m_MsgLabel != nullptr) {
            m_MsgLabel->Release();
        }
        delete this;
    }
}

void ObjInfo::AddRef() {
    asAtomicInc(m_RefCount);
}

void ObjInfo::Release() {
    if (asAtomicDec(m_RefCount) == 0) {
        delete this;
    }
}

void GoodsInfo::AddRef() {
    asAtomicInc(m_RefCount);
}

void GoodsInfo::Release() {
    if (asAtomicDec(m_RefCount) == 0) {
        delete this;
    }
}

void TradeGoodsInfo::AddRef() {
    asAtomicInc(m_RefCount);
}

void TradeGoodsInfo::Release() {
    if (asAtomicDec(m_RefCount) == 0) {
        delete this;
    }
}

}  // namespace shop

static ShopperInfo* CreateShopperInfo() {
    ShopperInfo* info = new ShopperInfo();
    info->AddRef();
    return info;
}

static ShopperInfo* CreateShopperInfo(as::string name, as::string fook_evt, as::string buy_evt, CScriptArray* msg_label) {
    ShopperInfo* info = new ShopperInfo();
    info->m_Name = name;
    info->m_FookEvt = fook_evt;
    info->m_BuyEvt = buy_evt;
    if (msg_label != nullptr) {
        info->m_MsgLabel = CScriptArray::Create(msg_label->GetArrayObjectType());
        info->m_MsgLabel->Resize(msg_label->GetSize());
        for (u32 i = 0; i < msg_label->GetSize(); i++) {
            as::string label = *static_cast<as::string*>(msg_label->At(i));
            *static_cast<as::string*>(info->m_MsgLabel->At(i)) = label;
        }
        msg_label->Release();
    } else {
        info->m_MsgLabel = nullptr;
    }
    info->AddRef();
    return info;
}

static ObjInfo* CreateObjInfo() {
    ObjInfo* info = new ObjInfo();
    info->AddRef();
    return info;
}

static ObjInfo* CreateObjInfo(as::string mapobj) {
    ObjInfo* info = new ObjInfo();
    info->m_MapObj = mapobj;
    info->AddRef();
    return info;
}

static GoodsInfo* CreateGoodsInfo() {
    GoodsInfo* info = new GoodsInfo();
    info->AddRef();
    return info;
}

static GoodsInfo* CreateGoodsInfo(as::string item_no, s32 sell_price, bool sold_out) {
    GoodsInfo* info = new GoodsInfo();
    info->m_ItemNo = item_no;
    info->m_SellPrice = sell_price;
    info->m_SoldOut = sold_out;
    info->AddRef();
    return info;
}

static TradeGoodsInfo* CreateTradeGoodsInfo() {
    TradeGoodsInfo* info = new TradeGoodsInfo();
    info->AddRef();
    return info;
}

static TradeGoodsInfo* CreateTradeGoodsInfo(as::string item_no, s32 trade_price, s32 original_trade_price) {
    TradeGoodsInfo* info = new TradeGoodsInfo();
    info->m_ItemNo = item_no;
    info->m_TradePrice = trade_price;
    info->m_OriginalTradePrice = original_trade_price;
    info->AddRef();
    return info;
}

static void Setup(CScriptArray* obj_list, const as::string& goods_list, ShopperInfo* shopper,
                  const as::string& trade_list, const as::string& house_mobj_id) {
    Setup_core(obj_list, goods_list, shopper, trade_list, house_mobj_id, false);
}

static void Mri07Setup(CScriptArray* obj_list, const as::string& goods_list, ShopperInfo* shopper,
                       const as::string& trade_list, const as::string& house_mobj_id) {
    Setup_core(obj_list, goods_list, shopper, trade_list, house_mobj_id, true);
}

static void DisplayOff() {
    shop::g_ShopWork.m_Flags &= ~shop::SHOP_FLAG_DISPLAY;
    as::Context::current()->done();
}

static void DisplayOnSelectMsg() {
    shop::g_ShopWork.m_Flags |= shop::SHOP_FLAG_SELECT_MSG;
    as::Context::current()->done();
}

static void DisplayOffSelectMsg() {
    shop::g_ShopWork.m_Flags &= ~shop::SHOP_FLAG_SELECT_MSG;
    as::Context::current()->done();
}

static as::string GetShopperName() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_Name;
}

HIDDEN void GetValue(as::string& namemsglabel, as::string& item_no, s32& sell_price);

static as::string GetShopMessage(s32 kind) {
    as::Context::current()->done();
    return *static_cast<as::string*>(shop::g_ShopWork.m_Shopper->m_MsgLabel->At(kind));
}

static void SetBuyItem(const as::string& item_id) {
    shop::g_ShopWork.m_BuyItem = item_id;
    as::Context::current()->done();
}

static void SetFookEventFunc(const as::string& func) {
    shop::g_ShopWork.m_Shopper->m_FookEvt = func;
    as::Context::current()->done();
}

static as::string GetFookEventFunc() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_FookEvt;
}

static as::string GetBuyEventFunc() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_BuyEvt;
}

HIDDEN s32 FindShopPoint(as::string& item_id);

HIDDEN bool CheckShopPoint(as::string& item_id, as::string& item_name);

HIDDEN void ShopPointItem(s32 point, as::string& item_id, as::string& item_name);

static void ExchangeShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 i = 0;
    for (shop::ShopPointItem* item = shop::g_ShopPointItems; item->m_Point != -1; item++, i++) {
        if (item->m_Point <= pouch->shopPoint && !(pouch->shopPointExchanged & (1u << i))) {
            pouch->shopPointExchanged |= 1u << i;
            break;
        }
    }
    as::Context::current()->done();
}

static s32 GetShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    as::Context::current()->done();
    return pouch->shopPoint;
}

HIDDEN void AddShopPoint(s32 point, s64 time_mri_07, s64 time_usu_01, s64 time_rsh_03);

static void ResetShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->shopPoint = 0;
    pouch->shopPointExchanged = 0;
    as::Context::current()->done();
}

HIDDEN void ArrangeDatabase();

HIDDEN void RestoreDatabase();

HIDDEN void GetNamePrice(const as::string& item_id, as::string& namemsglabel, s32& sell_price, s32& trade_price, s32& need_bp);

HIDDEN void GetNamePricestarBp(const as::string& item_id, as::string& namemsglabel, s32& trade_price, s32& batch_point);

HIDDEN void Close();

HIDDEN void ShopList();

// FAKE: the layout switches behind UIStart/UIEnd (0x7100681570 and 0x71006819b0; their `usu` flag
// is what separates UIStart from UIStart_usu); not decompiled yet.
HIDDEN void UIStartLayout(bool usu);
HIDDEN void UIEndLayout(bool usu);

// Runs `layout` for the item "shp0" if it is there, then ends the native.
static void UIStart() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIStartLayout(false);
    }
    as::Context::current()->done();
}

static void UIStart_usu() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIStartLayout(true);
    }
    as::Context::current()->done();
}

static void UIEnd() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIEndLayout(false);
    }
    as::Context::current()->done();
}

static void UIEnd_usu() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIEndLayout(true);
    }
    as::Context::current()->done();
}

static void UIDepositMode(bool flag) {
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr) {
        layer->playPartAnim("Lct_Info_Shop_03", flag ? "Info_Shop_In" : "Info_Shop_Out", 0, false, false, false);
    }
    as::Context::current()->done();
}

static void UIUpdate() {
    shop::UpdateShopInfo1();
    shop::UpdateShopInfo2();
    shop::UpdateShopInfo3();
}

static void UIHidePrice() {
    shop::g_ShopWork.m_PriceVisible = false;
    shop::DispUnitPrice(false);
    as::Context::current()->done();
}

static void UIShowPrice() {
    shop::g_ShopWork.m_PriceVisible = true;
    shop::DispUnitPrice(true);
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_SHOP_MSG_KIND_AreYouOk("shop", "const as_s32 SHOP_MSG_KIND_AreYouOk", &shop::SHOP_MSG_KIND_AreYouOk);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveNoMoney("shop", "const as_s32 SHOP_MSG_KIND_YouHaveNoMoney", &shop::SHOP_MSG_KIND_YouHaveNoMoney);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull", &shop::SHOP_MSG_KIND_YouHaveFull);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Thanks("shop", "const as_s32 SHOP_MSG_KIND_Thanks", &shop::SHOP_MSG_KIND_Thanks);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Welcome("shop", "const as_s32 SHOP_MSG_KIND_Welcome", &shop::SHOP_MSG_KIND_Welcome);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PushA("shop", "const as_s32 SHOP_MSG_KIND_PushA", &shop::SHOP_MSG_KIND_PushA);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoSellItem("shop", "const as_s32 SHOP_MSG_KIND_NoSellItem", &shop::SHOP_MSG_KIND_NoSellItem);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatDoYouSell("shop", "const as_s32 SHOP_MSG_KIND_WhatDoYouSell", &shop::SHOP_MSG_KIND_WhatDoYouSell);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_AreYouOk2("shop", "const as_s32 SHOP_MSG_KIND_AreYouOk2", &shop::SHOP_MSG_KIND_AreYouOk2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoSellAnd("shop", "const as_s32 SHOP_MSG_KIND_NoSellAnd", &shop::SHOP_MSG_KIND_NoSellAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SellAnd("shop", "const as_s32 SHOP_MSG_KIND_SellAnd", &shop::SHOP_MSG_KIND_SellAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Sell("shop", "const as_s32 SHOP_MSG_KIND_Sell", &shop::SHOP_MSG_KIND_Sell);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoKeepItem("shop", "const as_s32 SHOP_MSG_KIND_NoKeepItem", &shop::SHOP_MSG_KIND_NoKeepItem);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SorryNoKeep("shop", "const as_s32 SHOP_MSG_KIND_SorryNoKeep", &shop::SHOP_MSG_KIND_SorryNoKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatDoYouKeep("shop", "const as_s32 SHOP_MSG_KIND_WhatDoYouKeep", &shop::SHOP_MSG_KIND_WhatDoYouKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Keep("shop", "const as_s32 SHOP_MSG_KIND_Keep", &shop::SHOP_MSG_KIND_Keep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_KeepAnd("shop", "const as_s32 SHOP_MSG_KIND_KeepAnd", &shop::SHOP_MSG_KIND_KeepAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NotKeep("shop", "const as_s32 SHOP_MSG_KIND_NotKeep", &shop::SHOP_MSG_KIND_NotKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull2("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull2", &shop::SHOP_MSG_KIND_YouHaveFull2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatReturn("shop", "const as_s32 SHOP_MSG_KIND_WhatReturn", &shop::SHOP_MSG_KIND_WhatReturn);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Return("shop", "const as_s32 SHOP_MSG_KIND_Return", &shop::SHOP_MSG_KIND_Return);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ReturnAnd("shop", "const as_s32 SHOP_MSG_KIND_ReturnAnd", &shop::SHOP_MSG_KIND_ReturnAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SeeYou("shop", "const as_s32 SHOP_MSG_KIND_SeeYou", &shop::SHOP_MSG_KIND_SeeYou);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Menu("shop", "const as_s32 SHOP_MSG_KIND_Menu", &shop::SHOP_MSG_KIND_Menu);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YesNo("shop", "const as_s32 SHOP_MSG_KIND_YesNo", &shop::SHOP_MSG_KIND_YesNo);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointCheck("shop", "const as_s32 SHOP_MSG_KIND_PointCheck", &shop::SHOP_MSG_KIND_PointCheck);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchange("shop", "const as_s32 SHOP_MSG_KIND_PointExchange", &shop::SHOP_MSG_KIND_PointExchange);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchangeNG("shop", "const as_s32 SHOP_MSG_KIND_PointExchangeNG", &shop::SHOP_MSG_KIND_PointExchangeNG);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchange2("shop", "const as_s32 SHOP_MSG_KIND_PointExchange2", &shop::SHOP_MSG_KIND_PointExchange2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchangeNG2("shop", "const as_s32 SHOP_MSG_KIND_PointExchangeNG2", &shop::SHOP_MSG_KIND_PointExchangeNG2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_FirstShpping("shop", "const as_s32 SHOP_MSG_KIND_FirstShpping", &shop::SHOP_MSG_KIND_FirstShpping);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPointHelp("shop", "const as_s32 SHOP_MSG_KIND_ShopPointHelp", &shop::SHOP_MSG_KIND_ShopPointHelp);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPointHelpLoop("shop", "const as_s32 SHOP_MSG_KIND_ShopPointHelpLoop", &shop::SHOP_MSG_KIND_ShopPointHelpLoop);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopNext("shop", "const as_s32 SHOP_MSG_KIND_ShopNext", &shop::SHOP_MSG_KIND_ShopNext);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPoint999("shop", "const as_s32 SHOP_MSG_KIND_ShopPoint999", &shop::SHOP_MSG_KIND_ShopPoint999);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Request("shop", "const as_s32 SHOP_MSG_KIND_Request", &shop::SHOP_MSG_KIND_Request);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_OneMore("shop", "const as_s32 SHOP_MSG_KIND_OneMore", &shop::SHOP_MSG_KIND_OneMore);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Welcome2("shop", "const as_s32 SHOP_MSG_KIND_Welcome2", &shop::SHOP_MSG_KIND_Welcome2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SorryNoKeep2("shop", "const as_s32 SHOP_MSG_KIND_SorryNoKeep2", &shop::SHOP_MSG_KIND_SorryNoKeep2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoKeepItem2("shop", "const as_s32 SHOP_MSG_KIND_NoKeepItem2", &shop::SHOP_MSG_KIND_NoKeepItem2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull3("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull3", &shop::SHOP_MSG_KIND_YouHaveFull3);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NotKeep2("shop", "const as_s32 SHOP_MSG_KIND_NotKeep2", &shop::SHOP_MSG_KIND_NotKeep2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_FirstTo("shop", "const as_s32 SHOP_MSG_KIND_FirstTo", &shop::SHOP_MSG_KIND_FirstTo);
static as::RegisterGlobalProperty s_SHOP_POINT_MAX("shop", "as_s32 SHOP_POINT_MAX", &shop::SHOP_POINT_MAX);
static as::RegisterObjectType s_Type_ShopperInfo("shop", "ShopperInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_ShopperInfo_Factory("shop", "ShopperInfo", asFUNCTIONPR(CreateShopperInfo, (), ShopperInfo*), "ShopperInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ShopperInfo_Factory2("shop", "ShopperInfo", asFUNCTIONPR(CreateShopperInfo, (as::string, as::string, as::string, CScriptArray*), ShopperInfo*), "ShopperInfo@ f(string name, string fook_evt, string buy_evt, array<string>@ msg_label)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ShopperInfo_AddRef("shop", "ShopperInfo", asMETHOD(ShopperInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_ShopperInfo_Release("shop", "ShopperInfo", asMETHOD(ShopperInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_ShopperInfo_name("shop", "ShopperInfo", "string name", 0x0);
static as::RegisterObjectProperty s_ShopperInfo_fook_evt("shop", "ShopperInfo", "string fook_evt", 0x18);
static as::RegisterObjectProperty s_ShopperInfo_buy_evt("shop", "ShopperInfo", "string buy_evt", 0x30);
static as::RegisterObjectProperty s_ShopperInfo_msg_label("shop", "ShopperInfo", "array<string> msg_label", 0x48);
static as::RegisterObjectType s_Type_ObjInfo("shop", "ObjInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_ObjInfo_Factory("shop", "ObjInfo", asFUNCTIONPR(CreateObjInfo, (), ObjInfo*), "ObjInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ObjInfo_Factory2("shop", "ObjInfo", asFUNCTIONPR(CreateObjInfo, (as::string), ObjInfo*), "ObjInfo@ f(string mapobj)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ObjInfo_AddRef("shop", "ObjInfo", asMETHOD(ObjInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_ObjInfo_Release("shop", "ObjInfo", asMETHOD(ObjInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_ObjInfo_mapobj("shop", "ObjInfo", "string mapobj", 0x0);
static as::RegisterObjectType s_Type_GoodsInfo("shop", "GoodsInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_GoodsInfo_Factory("shop", "GoodsInfo", asFUNCTIONPR(CreateGoodsInfo, (), GoodsInfo*), "GoodsInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_GoodsInfo_Factory2("shop", "GoodsInfo", asFUNCTIONPR(CreateGoodsInfo, (as::string, s32, bool), GoodsInfo*), "GoodsInfo@ f(string item_no, int sell_price, bool sold_out=false)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_GoodsInfo_AddRef("shop", "GoodsInfo", asMETHOD(GoodsInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_GoodsInfo_Release("shop", "GoodsInfo", asMETHOD(GoodsInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_GoodsInfo_item_no("shop", "GoodsInfo", "string item_no", 0x0);
static as::RegisterObjectProperty s_GoodsInfo_sell_price("shop", "GoodsInfo", "int sell_price", 0x18);
static as::RegisterObjectType s_Type_TradeGoodsInfo("shop", "TradeGoodsInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Factory("shop", "TradeGoodsInfo", asFUNCTIONPR(CreateTradeGoodsInfo, (), TradeGoodsInfo*), "TradeGoodsInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Factory2("shop", "TradeGoodsInfo", asFUNCTIONPR(CreateTradeGoodsInfo, (as::string, s32, s32), TradeGoodsInfo*), "TradeGoodsInfo@ f(string item_no, int trade_price, int original_trade_price)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_AddRef("shop", "TradeGoodsInfo", asMETHOD(TradeGoodsInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Release("shop", "TradeGoodsInfo", asMETHOD(TradeGoodsInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_TradeGoodsInfo_item_no("shop", "TradeGoodsInfo", "string item_no", 0x0);
static as::RegisterObjectProperty s_TradeGoodsInfo_trade_price("shop", "TradeGoodsInfo", "int trade_price", 0x18);
static as::RegisterObjectProperty s_TradeGoodsInfo_original_trade_price("shop", "TradeGoodsInfo", "int original_trade_price", 0x1c);
static as::RegisterGlobalFunction s_Setup("shop", asFUNCTION(Setup), "void Setup(array<ObjInfo@>@ obj_list, const string& goods_list, ShopperInfo@ shopper, const string& trade_list, const string& house_mobj_id=\"\")");
static as::RegisterGlobalFunction s_Mri07Setup("shop", asFUNCTION(Mri07Setup), "void Mri07Setup(array<ObjInfo@>@ obj_list, const string& goods_list, ShopperInfo@ shopper, const string& trade_list, const string& house_mobj_id=\"\")");
static as::RegisterGlobalFunction s_DisplayOff("shop", asFUNCTION(DisplayOff), "void DisplayOff()");
static as::RegisterGlobalFunction s_DisplayOnSelectMsg("shop", asFUNCTION(DisplayOnSelectMsg), "void DisplayOnSelectMsg()");
static as::RegisterGlobalFunction s_DisplayOffSelectMsg("shop", asFUNCTION(DisplayOffSelectMsg), "void DisplayOffSelectMsg()");
static as::RegisterGlobalFunction s_GetShopperName("shop", asFUNCTION(GetShopperName), "string GetShopperName()");
static as::RegisterGlobalFunction s_GetValue("shop", asFUNCTION(GetValue), "void GetValue(string& namemsglabel, string& item_no, as_s32& sell_price)");
static as::RegisterGlobalFunction s_GetShopMessage("shop", asFUNCTION(GetShopMessage), "string GetShopMessage(int kind)");
static as::RegisterGlobalFunction s_SetBuyItem("shop", asFUNCTION(SetBuyItem), "void SetBuyItem(const string& item_id)");
static as::RegisterGlobalFunction s_SetFookEventFunc("shop", asFUNCTION(SetFookEventFunc), "void SetFookEventFunc(const string& func)");
static as::RegisterGlobalFunction s_GetFookEventFunc("shop", asFUNCTION(GetFookEventFunc), "string GetFookEventFunc()");
static as::RegisterGlobalFunction s_GetBuyEventFunc("shop", asFUNCTION(GetBuyEventFunc), "string GetBuyEventFunc()");
static as::RegisterGlobalFunction s_FindShopPoint("shop", asFUNCTION(FindShopPoint), "int FindShopPoint(string& item_id)");
static as::RegisterGlobalFunction s_CheckShopPoint("shop", asFUNCTION(CheckShopPoint), "bool CheckShopPoint(string& item_id, string& item_name)");
static as::RegisterGlobalFunction s_ShopPointItem("shop", asFUNCTION(ShopPointItem), "void ShopPointItem(int point, string& item_id, string& item_name)");
static as::RegisterGlobalFunction s_ExchangeShopPoint("shop", asFUNCTION(ExchangeShopPoint), "void ExchangeShopPoint()");
static as::RegisterGlobalFunction s_GetShopPoint("shop", asFUNCTION(GetShopPoint), "as_s32 GetShopPoint()");
static as::RegisterGlobalFunction s_AddShopPoint("shop", asFUNCTION(AddShopPoint), "void AddShopPoint(int point, as_s64 time_mri_07, as_s64 time_usu_01, as_s64 time_rsh_03)");
static as::RegisterGlobalFunction s_ResetShopPoint("shop", asFUNCTION(ResetShopPoint), "void ResetShopPoint()");
static as::RegisterGlobalFunction s_ArrangeDatabase("shop", asFUNCTION(ArrangeDatabase), "void ArrangeDatabase()");
static as::RegisterGlobalFunction s_RestoreDatabase("shop", asFUNCTION(RestoreDatabase), "void RestoreDatabase()");
static as::RegisterGlobalFunction s_GetNamePrice("shop", asFUNCTION(GetNamePrice), "void GetNamePrice(const string& item_id, string& namemsglabel, as_s32& sell_price, as_s32& trade_price, as_s32& need_bp)");
static as::RegisterGlobalFunction s_GetNamePricestarBp("shop", asFUNCTION(GetNamePricestarBp), "void GetNamePricestarBp(const string& item_id, string& namemsglabel, as_s32& trade_price, as_s32& batch_point)");
static as::RegisterGlobalFunction s_Close("shop", asFUNCTION(Close), "void Close()");
static as::RegisterGlobalFunction s_ShopList("shop", asFUNCTION(ShopList), "void ShopList()");
static as::RegisterGlobalFunction s_UIStart("shop", asFUNCTION(UIStart), "void UIStart()");
static as::RegisterGlobalFunction s_UIStart_usu("shop", asFUNCTION(UIStart_usu), "void UIStart_usu()");
static as::RegisterGlobalFunction s_UIEnd("shop", asFUNCTION(UIEnd), "void UIEnd()");
static as::RegisterGlobalFunction s_UIEnd_usu("shop", asFUNCTION(UIEnd_usu), "void UIEnd_usu()");
static as::RegisterGlobalFunction s_UIDepositMode("shop", asFUNCTION(UIDepositMode), "void UIDepositMode(bool flag)");
static as::RegisterGlobalFunction s_UIUpdate("shop", asFUNCTION(UIUpdate), "void UIUpdate()");
static as::RegisterGlobalFunction s_UIHidePrice("shop", asFUNCTION(UIHidePrice), "void UIHidePrice()");
static as::RegisterGlobalFunction s_UIShowPrice("shop", asFUNCTION(UIShowPrice), "void UIShowPrice()");
