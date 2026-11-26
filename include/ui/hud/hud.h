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
// Compares the numbers with those the status bar shows and starts the blinking of the changed
// ones; true when one changed this frame (0x710096bde0).
bool StatusWindowCheck();
// Builds the status bar ("Info_Status") the first time (0x71009684c0).
void Initialize();
// Clears the status bar's state (0x71009687e0).
void StatusReset();
// Sends the status bar out for a change of map (0x7100968990).
void StatusMapChange();

// Sets the flag that records the AC master's pictures were seen (0x71003e1ce0).
void SetAcMasterFlag();

// Whether a collection is complete: tattles, badges, recipes (0x710099ba00, 0x710099f830,
// 0x710099fa80).
bool IsCompleteMonosiri();
bool IsCompleteBadge();
bool IsCompleteCooking();

// Whether the status bar has finished what it was doing (0x710096cd00).
bool StatusIsIdle();
// Sets the frame of the partner's HP icon on the status bar (0x710096d27c).
void StatusPartyHpIconSet(s32 frame);

// The status bar's state bits (StatusWork::flags).
const u16 STATUS_OPENING = 0x1;
const u16 STATUS_CLOSING = 0x2;
const u16 STATUS_OPEN_PENDING = 0x4;
const u16 STATUS_CLOSE_PENDING = 0x8;
const u16 STATUS_OPENED = 0x10;
const u16 STATUS_FORCE_OPEN = 0x40;
const u16 STATUS_FORCE_CLOSE = 0x80;
const u16 STATUS_COIN_HOLD = 0x400;
const u16 STATUS_COIN_MAX = 0x800;  // the coin counter plays "Info_Status_Coin_Max" next
const u16 STATUS_WIN_HIDDEN = 0x1000;
const u16 STATUS_CLOSED = 0x20;
const u16 STATUS_STATUS_ONLY = 0x2000;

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
    s32 selected;  // 0x8: the row whose unit plays its selected animation, -1 for none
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
    u16 flags;  // WIN_OPEN_DISABLED, WIN_HIDDEN, WIN_LECTURE_KEY_OFF
    u8 pad_2[0x1c - 0x2];
    s32 lectureStep;  // 0x1c: how far the lecture shown by gor_02's script has come
    u8 pad_20[0x24 - 0x20];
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
    // Where the menu's cursor finger points (-1000, 0 when it is off the screen).
    f32 cursorX;  // 0x1d4
    f32 cursorY;  // 0x1d8
    u8 pad_1dc[0x1f8 - 0x1dc];
    s32 sortBusy;  // 0x1f8: the sort window is still open
    s32 sortDescending;  // 0x1fc: the sort window's order is last to first
    u8 pad_200[0x258 - 0x200];
    s32 partyChanged;  // 0x258: set once a partner was chosen in the party menu
    // The party menu's partners (party ids) in the order of its wheel, and their count.
    s32 partyIds[7];   // 0x25c
    s32 partyEntry;    // 0x278: the entry of the partner under the cursor in the party table
    s32 partyCursor;   // 0x27c
    s32 partyCount;    // 0x280
    f32 partyAngle;    // 0x284: the wheel's turn, and where it is turning to (degrees)
    f32 partyAngleTo;  // 0x288
    u8 pad_28c[0x29c - 0x28c];
    s32 partyFront;    // 0x29c: the place on the wheel at the front
    f32 partyTimer;    // 0x2a0: frames left before the chosen partner takes over
    s32 partyState;    // 0x2a4
    s32 partySkillCount;  // 0x2a8: the partner's moves shown (its rank plus two)
    u8 pad_2ac[0x2b0 - 0x2ac];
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
    s32 mailSelected;    // 0x2f0: the mail unit playing its selected animation, -1 for none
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
    u8 pad_463;
    s32 badgeState;      // 0x464: WIN_BADGE_STATE_*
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
    // The crystal star page's sounds: its choice sound ("SE_SYS_Menu_StarStone_Decide"), then
    // each star's turning sound.
    snd::Handle stoneDecideVoice;  // 0xfd8
    snd::Handle stoneVoices[7];    // 0xfe8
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
    u8 pad_14e8[0x14ec - 0x14e8];
    s32 memoStarPieceCursor;  // 0x14ec: the selected button of the star piece list
    u8 pad_14f0[0x1500 - 0x14f0];
    std::vector<std::string> memoShines;      // 0x1500
    u8 pad_1518[0x151c - 0x1518];
    s32 memoShineCursor;  // 0x151c: the selected button of the shine sprite list
    u8 pad_1520[0x1530 - 0x1520];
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
// Set with WIN_HIDDEN while gor_02's lecture runs (lectureOn); lectureSetKeyOffFlag sets it.
const u16 WIN_LECTURE_KEY_OFF = 0x800;
const u16 WIN_CLOSING = 0x8000;  // set by winMenuOut
extern __attribute__((visibility("hidden"))) WinWork g_WinWork;

// The status bar's blinking parts (StatusWork::blink): which parts blink, and for how many frames.
struct StatusBlinkWork {
    u32 flags;  // STATUS_BLINK_*
    u32 changed;  // STATUS_BLINK_*: the numbers that changed since the bar last showed them
    f32 frames;
};

const u32 STATUS_BLINK_MARIO_HP = 0x1;
const u32 STATUS_BLINK_FP = 0x2;
const u32 STATUS_BLINK_AP = 0x4;
const u32 STATUS_BLINK_PARTY_HP = 0x8;
const u32 STATUS_BLINK_COIN = 0x10;

// The numbers the status bar shows: Mario's, the partner's and the pouch's.
struct StatusValues {
    s16 hp;
    s16 maxHp;
    s16 fp;
    s16 maxFp;
    s16 partyId;     // 0x8: 0 for none
    s16 partyHp;
    s16 partyMaxHp;
    s16 starPoint;   // 0xe
    s16 coin;        // 0x10
    s16 ap;          // 0x12
    s16 apShown;     // 0x14: the star power on the gauge while it fills (not taken by
                     // GetStatusValues)
    s16 maxAp;       // 0x16
};

// Which unit's HP the status bar shows big (StatusWork::hpMode).
const s32 STATUS_HP_DEFAULT = 0;
const s32 STATUS_HP_MARIO = 1;
const s32 STATUS_HP_PARTY = 2;

// The status bar's state (0x7102604760; unit ui/hud_4).
struct StatusWork {
    u16 flags;  // STATUS_*
    u8 pad_2[0x18 - 0x2];
    // Divides the frames of the bar's slide in and out (1 after a reset).
    f32 slideSpeed;         // 0x18
    u8 pad_1c[0x2c - 0x1c];
    f32 shownPos[2];        // 0x2c: x, y of the bar when in (-304, 208 after a reset)
    u8 pad_34[0x3c - 0x34];
    f32 hiddenPos[2];       // 0x3c: x, y of the bar when out (-304, 334 after a reset)
    u8 pad_44[0x4c - 0x44];
    StatusValues shown;     // 0x4c: what the bar shows now
    u8 pad_64[0x70 - 0x64];
    math::Vec3 marioPos;    // 0x70: where Mario stood when the bar last looked
    s32 idleFrames;         // 0x80
    f32 stayFrames;         // 0x84: frames the bar stays in after a change
    u8 pad_88[0x8c - 0x88];
    StatusBlinkWork blink;  // 0x8c
    u8 pad_98;
    bool coinOnly;          // 0x99: the last change was to the coins alone
    u8 pad_9a;
    bool winStopCheck;      // 0x9b: set by btl::ui::StatusWinStopCheckValue
    s32 hpMode;             // 0x9c: STATUS_HP_*
};
static_assert(offsetof(StatusWork, shown) == 0x4c, "StatusWork layout");
static_assert(offsetof(StatusWork, blink) == 0x8c, "StatusWork layout");
static_assert(sizeof(StatusWork) == 0xa0, "StatusWork layout");
extern __attribute__((visibility("hidden"))) StatusWork g_StatusWork;

}  // namespace hud
}  // namespace ui
