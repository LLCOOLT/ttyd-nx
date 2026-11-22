#pragma once

// The constants registered in script namespace shop, in the order main stores them (.rodata).

#include "types.h"

namespace shop {

const s32 SHOP_MSG_KIND_AreYouOk = 0;
const s32 SHOP_MSG_KIND_YouHaveNoMoney = 1;
const s32 SHOP_MSG_KIND_YouHaveFull = 2;
const s32 SHOP_MSG_KIND_Thanks = 3;
const s32 SHOP_MSG_KIND_Welcome = 4;
const s32 SHOP_MSG_KIND_PushA = 5;
const s32 SHOP_MSG_KIND_NoSellItem = 6;
const s32 SHOP_MSG_KIND_WhatDoYouSell = 7;
const s32 SHOP_MSG_KIND_AreYouOk2 = 8;
const s32 SHOP_MSG_KIND_NoSellAnd = 9;
const s32 SHOP_MSG_KIND_SellAnd = 10;
const s32 SHOP_MSG_KIND_Sell = 11;
const s32 SHOP_MSG_KIND_NoKeepItem = 12;
const s32 SHOP_MSG_KIND_SorryNoKeep = 13;
const s32 SHOP_MSG_KIND_WhatDoYouKeep = 14;
const s32 SHOP_MSG_KIND_Keep = 15;
const s32 SHOP_MSG_KIND_KeepAnd = 16;
const s32 SHOP_MSG_KIND_NotKeep = 17;
const s32 SHOP_MSG_KIND_YouHaveFull2 = 18;
const s32 SHOP_MSG_KIND_WhatReturn = 19;
const s32 SHOP_MSG_KIND_Return = 20;
const s32 SHOP_MSG_KIND_ReturnAnd = 21;
const s32 SHOP_MSG_KIND_SeeYou = 22;
const s32 SHOP_MSG_KIND_Menu = 23;
const s32 SHOP_MSG_KIND_YesNo = 24;
const s32 SHOP_MSG_KIND_PointCheck = 25;
const s32 SHOP_MSG_KIND_PointExchange = 26;
const s32 SHOP_MSG_KIND_PointExchangeNG = 27;
const s32 SHOP_MSG_KIND_PointExchange2 = 28;
const s32 SHOP_MSG_KIND_PointExchangeNG2 = 29;
const s32 SHOP_MSG_KIND_FirstShpping = 30;
const s32 SHOP_MSG_KIND_ShopPointHelp = 31;
const s32 SHOP_MSG_KIND_ShopPointHelpLoop = 32;
const s32 SHOP_MSG_KIND_ShopNext = 33;
const s32 SHOP_MSG_KIND_ShopPoint999 = 34;
const s32 SHOP_MSG_KIND_Request = 35;
const s32 SHOP_MSG_KIND_OneMore = 36;
const s32 SHOP_MSG_KIND_Welcome2 = 37;
const s32 SHOP_MSG_KIND_SorryNoKeep2 = 38;
const s32 SHOP_MSG_KIND_NoKeepItem2 = 39;
const s32 SHOP_MSG_KIND_YouHaveFull3 = 40;
const s32 SHOP_MSG_KIND_NotKeep2 = 41;
const s32 SHOP_MSG_KIND_FirstTo = 42;
// The most shop points the pouch holds; the script registers it without `const`.
const s32 SHOP_POINT_MAX = 300;

}  // namespace shop
