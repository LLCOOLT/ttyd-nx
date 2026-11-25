#pragma once

// The HUD's free functions and state (units ui/hud_4 0x71009679fc and ui/hud/select_window). Not
// decompiled yet; names after the ui::hud natives that call them.

#include <stddef.h>

#include <string>
#include <vector>

#include "math/vector.h"
#include "msg/handle.h"
#include "snd/handle_ptr.h"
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
    u8 pad_20[0x48 - 0x20];
    bool sortLast;       // 0x48: the sort by place puts it after the others of its place
};

// A text of the log.
struct WinLogText {
    std::string text;
    bool enabled;  // 0x18: the log's button for it can be chosen (winLogCursorMove)
    u8 pad_19[0x28 - 0x19];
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

// A letter of the item menu's mail list.
struct WinMailEntry {
    u8 order;          // its place by arrival
    std::string name;  // 0x8: its name in the mail data
};
static_assert(sizeof(WinMailEntry) == 0x20, "WinMailEntry layout");

// The mail list: a vector (the unit's initialiser and WinWork's destructor treat it as one). The
// conversion lets code written against the first element's pointer read it.
struct WinMailList : std::vector<WinMailEntry> {
    operator WinMailEntry*() { return data(); }
};

// An entry of the badge menu's list.
struct WinBadgeEntry {
    bool have;  // set for every badge the pouch holds
    s32 slot;   // 0x4: its place among the pouch's badges
    s32 id;     // 0x8: the badge's index in the item table
};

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
    u8 pad_18c[0x1a0 - 0x18c];
    s32 menuTextMenu;  // 0x1a0: the menu of the text last set (winExplainSet)
    u8 pad_1a4[0x1a8 - 0x1a4];
    std::string menuText;  // 0x1a8: the text last set, so that the same text is not set again
    s32 menuTextLine;   // 0x1c0: the first line shown of that text
    s32 menuTextLines;  // 0x1c4: its line count plus one
    u8 pad_1c8[0x1d0 - 0x1c8];
    f32 logWindowOffset;  // 0x1d0: 160 once the log's window is closed (winLogWindowOut)
    u8 pad_1d4[0x1f8 - 0x1d4];
    s32 sortBusy;  // 0x1f8: the sort window is still open
    s32 sortDescending;  // 0x1fc: the sort window's order is last to first
    u8 pad_200[0x2b0 - 0x200];
    s32 itemState;       // 0x2b0: WIN_ITEM_STATE_*
    s32 itemList;        // 0x2b4: WIN_ITEM_LIST_*
    s32 itemCursor[2];   // 0x2b8: by item menu list (WIN_ITEM_LIST_ITEM, _KEY)
    s32 itemTop[2];      // 0x2c0
    f32 itemScroll[2];    // 0x2c8: how far each list is scrolled
    f32 itemScrollTo[2];  // 0x2d0: where each list is scrolling to
    u8 pad_2d8[0x2e4 - 0x2d8];
    s32 mailScroll;      // 0x2e4
    s32 mailCount;       // 0x2e8
    s32 mailSelect;      // 0x2ec
    u8 pad_2f0[0x2f4 - 0x2f0];
    s32 mailCursor;      // 0x2f4
    s32 mailTop;         // 0x2f8
    u8 pad_2fc[0x300 - 0x2fc];
    WinMailList mails;  // 0x300: the mail list
    u8 pad_318[0x328 - 0x318];
    std::string mailOpenId;  // 0x328: the mail being opened (pouch::PouchData::openMail)
    snd::Handle mailVoice;   // 0x340: the sound of the open mail
    s32 pad_350;
    u8 pad_354[0x360 - 0x354];
    s16 keyIds[0x80];    // 0x360: the important things, by index in the item table
    s16 keyCount;        // 0x460
    bool itemWindowOpen;  // 0x462: the item window shows something (winItemWindowClose)
    u8 pad_463[0x468 - 0x463];
    s32 badgeList;       // 0x468: the badge menu's open list: 0 the badges held, 1 those worn
    s32 badgeCursor[2];  // 0x46c: by badge menu list
    s32 badgeTop[2];     // 0x474
    f32 badgeScroll[2];    // 0x47c: how far each list is scrolled
    f32 badgeScrollTo[2];  // 0x484: where each list is scrolling to
    WinBadgeEntry badgeEntries[200];  // 0x48c: the badge menu's list
    s32 badgeEntryCount;              // 0xdec
    u8 pad_df0[0xdf4 - 0xdf0];
    s32 logMenu;   // 0xdf4: the log's open list (WIN_LOG_*)
    s32 logCursor;  // 0xdf8: the log's chosen button, two to a row
    u8 pad_dfc[0xe08 - 0xdfc];
    WinLogText logTexts[8];  // 0xe08
    u8 pad_f48[0xf50 - 0xf48];
    std::vector<s32> logEntries;  // 0xf50
    u8 pad_f68[0xf70 - 0xf68];
    u64 pad_f70 = 0;
    u64 pad_f78 = 0;
    u64 pad_f80 = 0;
    u64 pad_f88 = 0;
    u64 pad_f90 = 0;
    u64 pad_f98 = 0;
    u8 pad_fa0[0xfac - 0xfa0];
    s32 stoneCount;        // 0xfac: the crystal stars found (the log's star stone page)
    u8 pad_fb0[0xfbc - 0xfb0];
    f32 stoneScales[7];    // 0xfbc: by crystal star; 1 once the page opens
    // The log's sounds; the first is the crystal stars' "SE_SYS_Menu_StarStone_Decide".
    snd::Handle logVoices[8];  // 0xfd8
    WinItemList logBadgeList;  // 0x1058
    WinItemList logFoodList;   // 0x1270
    u8 pad_1488[0x1490 - 0x1488];
    s32 logEnemyCursor;        // 0x1490
    s32 logEnemyTop;           // 0x1494
    std::vector<const WinMonosiriEntry*> logEnemies;  // 0x1498: the tattle log's enemies
    u8 pad_14b0[0x14d0 - 0x14b0];
    // The numbers of the star pieces and shine sprites found, as the memo lists name them
    // ("un_starpiece_00" + number, "un_supercoin_00" + number).
    std::vector<std::string> memoStarPieces;  // 0x14d0
    u8 pad_14e8[0x1500 - 0x14e8];
    std::vector<std::string> memoShines;      // 0x1500
    u8 pad_1518[0x1530 - 0x1518];
    std::string logMessage0;  // 0x1530
    std::string logMessage1;
    std::string logMessage2;
    std::string logMessage3;
    snd::Handle logVoice;     // 0x1590
    u8 pad_15a0[0x16b0 - 0x15a0];
    math::Vec3 logPos;        // 0x16b0
    u8 pad_16c0[0x17d0 - 0x16c0];
    std::vector<s32> logSlots;  // 0x17d0
    u8 pad_17e8[0x1800 - 0x17e8];
    msg::Handle<msg::Message> message;  // 0x1800
    u8 pad_1820[0x1834 - 0x1820];
    f32 itemRowHeight;  // 0x1834: how far the item lists scroll for one row
    // [1] is the page on screen, -1 for none (winMenuOut hides it and clears both).
    s32 shownMenus[2];  // 0x1838
};

static_assert(offsetof(WinWork, logMenu) == 0xdf4, "WinWork layout");
static_assert(sizeof(WinWork) == 0x1840, "WinWork layout");
static_assert(offsetof(WinWork, logFoodList) == 0x1270, "WinWork layout");

const u16 WIN_OPEN_DISABLED = 0x1;
const u16 WIN_HIDDEN = 0x1000;
const u16 WIN_CLOSING = 0x8000;  // set by winMenuOut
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
