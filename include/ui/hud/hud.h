#pragma once

// The HUD's free functions and state (units ui/hud_4 0x71009679fc and ui/hud/select_window). Not
// decompiled yet; names after the ui::hud natives that call them.

#include <stddef.h>

#include <vector>

#include "types.h"

namespace ui {
namespace hud {

// Flashes parts of the status bar (0x710096c3a0) or its coin / star point counter (0x710096c510,
// 0x710096c5c0).
void StatusFlash(bool mario, bool party, bool fp, bool sp);
void StatusFlashCoin();
void StatusFlashStarPoint();
// Whether the status bar's flashing has ended (0x710096c670).
bool StatusFlashIsEnd();
// Blinks the status bar's AP gauge for `frames` frames (0x710096cc00).
void StatusAPBlink(s32 frames);
// Opens or closes the status bar in battle as its state asks (0x710096bde0).
void StatusWindowCheck();

// Sets the flag that records the AC master's pictures were seen (0x71003e1ce0).
void SetAcMasterFlag();

// Whether a collection is complete: tattles, badges, recipes (0x710099ba00, 0x710099f830,
// 0x710099fa80).
bool IsCompleteMonosiri();
bool IsCompleteBadge();
bool IsCompleteCooking();

// Whether the status bar has finished what it was doing (0x710096cd00).
bool StatusIsIdle();

// The status bar's state bits (0x7102604760).
const u16 STATUS_OPENING = 0x1;
const u16 STATUS_CLOSING = 0x2;
const u16 STATUS_OPEN_PENDING = 0x4;
const u16 STATUS_CLOSE_PENDING = 0x8;
const u16 STATUS_OPENED = 0x10;
const u16 STATUS_FORCE_OPEN = 0x40;
const u16 STATUS_FORCE_CLOSE = 0x80;
const u16 STATUS_COIN_HOLD = 0x400;
const u16 STATUS_WIN_HIDDEN = 0x1000;
const u16 STATUS_CLOSED = 0x20;
const u16 STATUS_STATUS_ONLY = 0x2000;
extern __attribute__((visibility("hidden"))) u16 g_StatusFlags;

// An enemy of the tattle log ("menu_monosiri_*").
struct WinMonosiriEntry {
    s32 no;              // its number in the log ("msg_menu_sort_number")
    u8 pad_4[0x10 - 0x4];
    const char* kind;    // 0x10: the unit kind ("RAMPELL")
    const char* name;    // 0x18: the message of its name ("btl_un_rampell")
};

// A tab of the pause menu.
struct WinTab {
    s32 menu;          // the WinMenu it opens (ui/hud/win_model.h)
    f32 x;             // 0x4
    f32 y;             // 0x8
    u8 pad_c[0x18 - 0xc];
    const char* msg;   // 0x18: its title ("msg_menu_mario", ...)
};

// A menu's sheet in the pause menu's stack of sheets.
struct WinSheet {
    s32 menu;   // the WinMenu on it
    f32 x;      // 0x4
    f32 y;      // 0x8
    s32 timer;  // 0xc: frames left of its move
    u8 pad_10[0x14 - 0x10];
};

// The state of the pause menu that opens menu `menu` (WinWork::state).
const s32 WIN_STATE_MENU = 11;

// A scrolling list of items of the pause menu, by index in the item table.
struct WinItemList {
    s32 count;
    s32 cursor;
    u8 pad_8[0xc - 0x8];
    s32 top;      // 0xc: the first row shown
    s32 topPrev;  // 0x10
    f32 scroll;   // 0x14
    s16 ids[0x100];
};
static_assert(sizeof(WinItemList) == 0x218, "WinItemList layout");

// The state of the HUD's window (status bar) opening (0x710255ad60; winOpen, winMarioMain).
struct WinWork {
    u16 flags;  // WIN_OPEN_DISABLED, WIN_HIDDEN
    u8 pad_2[0x24 - 0x2];
    bool openRequested;
    u8 pad_25[0x28 - 0x25];
    s32 openTimer;
    s32 state;     // 0x2c: WIN_STATE_*; a menu's is WIN_STATE_MENU + its WinMenu
    u8 pad_30[0x44 - 0x30];
    s32 tab;       // 0x44: the open tab
    s32 tabCount;  // 0x48
    u8 pad_4c[0x50 - 0x4c];
    WinTab tabs[6];  // 0x50
    // The menus' sheets, the open one first: a tab change pushes the others back.
    WinSheet sheets[6];  // 0x110
    s32 sortReturnState;  // 0x188: the item menu's state to go back to from the sort window
    u8 pad_18c[0x1f8 - 0x18c];
    s32 sortBusy;  // 0x1f8: the sort window is still open
    s32 sortDescending;  // 0x1fc: the sort window's order is last to first
    u8 pad_200[0x2b0 - 0x200];
    s32 itemState;       // 0x2b0: WIN_ITEM_STATE_*
    s32 itemList;        // 0x2b4: WIN_ITEM_LIST_*
    s32 itemCursor[2];   // 0x2b8: by item menu list (WIN_ITEM_LIST_ITEM, _KEY)
    s32 itemTop[2];      // 0x2c0
    u8 pad_2c8[0x2e8 - 0x2c8];
    s32 mailCount;       // 0x2e8
    u8 pad_2ec[0x2f4 - 0x2ec];
    s32 mailCursor;      // 0x2f4
    s32 mailTop;         // 0x2f8
    u8 pad_2fc[0x360 - 0x2fc];
    s16 keyIds[0x80];    // 0x360: the important things, by index in the item table
    s16 keyCount;        // 0x460
    u8 pad_462[0x46c - 0x462];
    s32 badgeCursor[2];  // 0x46c: by badge menu list
    s32 badgeTop[2];     // 0x474
    u8 pad_47c[0xdf4 - 0x47c];
    s32 logMenu;   // 0xdf4: the log's open list (WIN_LOG_*)
    u8 pad_df8[0x1058 - 0xdf8];
    WinItemList logBadgeList;  // 0x1058
    WinItemList logFoodList;   // 0x1270
    u8 pad_1488[0x1490 - 0x1488];
    s32 logEnemyCursor;        // 0x1490
    s32 logEnemyTop;           // 0x1494
    std::vector<const WinMonosiriEntry*> logEnemies;  // 0x1498: the tattle log's enemies
};

static_assert(offsetof(WinWork, logMenu) == 0xdf4, "WinWork layout");
static_assert(offsetof(WinWork, logFoodList) == 0x1270, "WinWork layout");

const u16 WIN_OPEN_DISABLED = 0x1;
const u16 WIN_HIDDEN = 0x1000;
extern __attribute__((visibility("hidden"))) WinWork g_WinWork;

// The status bar's blinking parts (0x71026047ec): which parts blink, and for how many frames.
struct StatusBlinkWork {
    u32 flags;  // STATUS_BLINK_*
    u8 pad_4[0x8 - 0x4];
    f32 frames;
};

const u32 STATUS_BLINK_MARIO_HP = 0x1;
const u32 STATUS_BLINK_FP = 0x2;
const u32 STATUS_BLINK_AP = 0x4;
const u32 STATUS_BLINK_PARTY_HP = 0x8;
extern __attribute__((visibility("hidden"))) StatusBlinkWork g_StatusBlink;

// Set by btl::ui::StatusWinStopCheckValue (0x71026047fb).
extern __attribute__((visibility("hidden"))) bool g_StatusWinStopCheck;

}  // namespace hud
}  // namespace ui
