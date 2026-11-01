#pragma once

// The item and option selection window (RTTI ui::hud::SelectWindow; its code is the unit at
// 0x71009915f0). Only the members the window natives use are mapped.

#include "types.h"

namespace ui {
namespace hud {

// The state of the select window's list (the object at SelectWindow + 0xa50; the class name is
// not known).
struct SelectWork {
    struct Item {
        u16 flags;  // ITEM_CHECKED, ITEM_CHECKED_MANY
        u8 pad_2[4];
        u16 pouchIndex;
    };

    // WORK_CLOSED, WORK_PRESS_Y
    u16 flags;
    u8 pad_2[2];
    s32 closeRequests;
    s32 cursor;
    u8 pad_c[0x2c - 0xc];
    Item items[1];
};

const u16 WORK_CLOSED = 0x4000;
const u16 WORK_PRESS_Y = 0x8000;
const u16 ITEM_CHECKED = 0x10;
const u16 ITEM_CHECKED_MANY = 0x20;

// The kinds of select window (script constants window::WINMGR_SELECT_*).
const s32 WINMGR_SELECT_KEYITEM = 0;
const s32 WINMGR_SELECT_ITEM = 1;
const s32 WINMGR_SELECT_ITEM_DISCARD = 2;
const s32 WINMGR_SELECT_BADGE = 3;
const s32 WINMGR_SELECT_SHOP_SELL = 4;
const s32 WINMGR_SELECT_SHOP_LEAVE = 5;
const s32 WINMGR_SELECT_SHOP_RECEIVE = 6;
const s32 WINMGR_SELECT_MODE_PARTYSELECT = 7;
const s32 WINMGR_SELECT_MODE_PARTYUP = 8;
const s32 WINMGR_SELECT_MODE_PARTYDOWN = 9;
const s32 WINMGR_SELECT_MODE_MARIOLEVELUP = 10;
const s32 WINMGR_SELECT_MODE_MARIOLEVELDOWN = 11;
const s32 WINMGR_SELECT_MODE_BADGEBUY = 12;
const s32 WINMGR_SELECT_MODE_BADGESELL = 13;
const s32 WINMGR_SELECT_MODE_BADGECHANGE = 14;
const s32 WINMGR_SELECT_MODE_BOTTAKURUCHANGE = 15;
const s32 WINMGR_SELECT_MODE_BOTTAKURU100 = 16;
const s32 WINMGR_SELECT_MODE_BOTTAKURU_WIN = 17;
const s32 WINMGR_SELECT_MODE_BOTTAKURU_DOU = 18;
const s32 WINMGR_SELECT_MODE_BTERESACHANGE = 19;
const s32 WINMGR_SELECT_MODE_JOHOYAPERFECT = 20;
const s32 WINMGR_SELECT_MODE_LUIGI = 21;
const s32 WINMGR_SELECT_MODE_SEVENWONDERS = 22;
const s32 WINMGR_SELECT_MODE_MOKORIM = 23;
const s32 WINMGR_SELECT_MODE_JOHOYAKETI = 24;
const s32 WINMGR_SELECT_ITEM_COOK = 25;
const s32 WINMGR_SELECT_MODE_QUEST = 26;
const s32 WINMGR_SELECT_MODE_ACMASTER = 27;
const s32 WINMGR_SELECT_BADGE_DISCARD = 28;

class SelectWindow {
public:
    virtual ~SelectWindow();

    // The title shown with the next window (0x71009a68e4).
    void setArgTitle(const char* title);
    void setSelectable(s32 index, bool selectable, bool sameMode);  // 0x71009a7e10

    u8 pad_8[0x60 - 0x8];
    s32 m_Price;
    u8 pad_64[0xa50 - 0x64];
    SelectWork* m_Work;
    u8 pad_a58[0xa68 - 0xa58];
    s32 m_Arg;
};

}  // namespace hud
}  // namespace ui
