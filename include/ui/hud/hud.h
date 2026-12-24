#pragma once

// The HUD's free functions and state (src/ui/hud/status_bar.cpp and select_window.cpp), named after the ui::hud
// natives that call them.

#include <stddef.h>

#include <string>
#include <vector>

#include "math/vector.h"
#include "msg/handle.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/fld/data/ui_data.h"
#include "wld/system.h"

namespace fs {
class BntxFile;
}  // namespace fs

/**
 * The HUD's icon archives: the 2D icons and the 3D ones, opened by the field's disposMap and released by its
 * releaseMap.
 */
extern fs::BntxFile* g_BattleIconFile;
extern fs::BntxFile* g_Icon3dFile;

namespace ui {
namespace hud {

class Selector;

/** Flashes parts of the status bar or its coin / star point counter. */
void StatusFlash(bool mario, bool party, bool fp, bool sp);
void StatusFlashCoin();
void StatusFlashStarPoint();
/** Whether the status bar's flashing has ended. */
bool StatusFlashIsEnd();
/** Blinks the status bar's AP gauge for `frames` frames. */
void StatusAPBlink(s32 frames);
/**
 * Compares the numbers with those the status bar shows and starts the blinking of the changed ones; true when
 * one changed this frame.
 */
bool StatusWindowCheck();
/** The status bar's frame, run from the field's update. */
void StatusWindowMain();
/** Builds the status bar ("Info_Status") the first time. */
void Initialize();
/** Clears the status bar's state. */
void StatusReset();
/** Sends the status bar out for a change of map. */
void StatusMapChange();
/** Whether g_CounterEntries is set up (see script/game.h). */
extern bool g_CounterReady;

/** Sets the flag that records the AC master's pictures were seen. */
void SetAcMasterFlag();

/** Whether a collection is complete: tattles, badges, recipes. */
bool IsCompleteMonosiri();
bool IsCompleteBadge();
bool IsCompleteCooking();

/** Whether the status bar has finished what it was doing. */
bool StatusIsIdle();
/** Sets the frame of the partner's HP icon on the status bar. */
void StatusPartyHpIconSet(s32 frame);
/**
 * Writes text `label` with `value` inserted to the status bar's text node `node` ("locator/name" or a name of
 * the layout's own model), unless it already shows `value`.
 */
void StatusSetText(const std::string& node, const std::string& label, s32 value);

/** The status bar's state bits (StatusWork::flags). */
const u16 STATUS_OPENING = 0x1;  // on its way in, or in
const u16 STATUS_CLOSING = 0x2;  // on its way out, or out
const u16 STATUS_OPEN_PENDING = 0x4;   // the next frame starts the slide in
const u16 STATUS_CLOSE_PENDING = 0x8;  // the next frame starts the slide out
const u16 STATUS_OPENED = 0x10;        // held open by the scripts
const u16 STATUS_CLOSED = 0x20;        // held closed by the scripts
const u16 STATUS_FORCE_OPEN = 0x40;    // starts the slide in, as STATUS_OPEN_PENDING
const u16 STATUS_FORCE_CLOSE = 0x80;   // starts the slide out, as STATUS_CLOSE_PENDING
const u16 STATUS_SHOWN_WAITING = 0x100;  // it opened because Mario stands still or by the button; nothing tests it
const u16 STATUS_COINS_ALONE = 0x200;    // only the coin counter slides in or out
const u16 STATUS_COIN_HOLD = 0x400;      // the coin counter stays in while the rest goes out (the shops)
const u16 STATUS_COIN_MAX = 0x800;       // the coin counter plays "Info_Status_Coin_Max" next
const u16 STATUS_WIN_HIDDEN = 0x1000;
const u16 STATUS_STATUS_ONLY = 0x2000;  // shows the bar as if a number had changed

struct MonosiriData;

/** A text of the log. */
struct WinLogText {
    s32 page;  // WIN_LOG_PAGE_* (ui/hud/win_root.h): the page the button opens
    std::string text;  // 0x8
    bool enabled;  // 0x20: the log's button for it can be chosen (winLogCursorMove)
    u8 pad_21[0x28 - 0x21];
};
static_assert(sizeof(WinLogText) == 0x28, "WinLogText layout");
static_assert(offsetof(WinLogText, enabled) == 0x20, "WinLogText layout");

/**
 * WinTab::state: a tab waits for its turn, slides in from above and stays; when the menu closes, it waits again
 * and slides out.
 */
const s32 WIN_TAB_STATE_OPEN = 0;
const s32 WIN_TAB_STATE_WAIT_IN = 1;
const s32 WIN_TAB_STATE_IN = 2;
const s32 WIN_TAB_STATE_SHOWN = 3;
const s32 WIN_TAB_STATE_CLOSE = 10;
const s32 WIN_TAB_STATE_WAIT_OUT = 11;
const s32 WIN_TAB_STATE_OUT = 12;

/** A tab of the pause menu. */
struct WinTab {
    s32 menu;          // the WinMenu it opens (ui/hud/win_model.h)
    f32 x;             // 0x4
    f32 y;             // 0x8
    s32 state;         // 0xc: WIN_TAB_STATE_*
    s32 timer;         // 0x10: frames left to wait, or into the slide
    u8 pad_14[0x18 - 0x14];
    const char* msg;   // 0x18: its title ("msg_menu_mario", ...)
};
static_assert(sizeof(WinTab) == 0x20, "WinTab layout");
static_assert(offsetof(WinTab, msg) == 0x18, "WinTab layout");

/** WinSheet::state. Each move has a state that starts it and one that counts its frames. */
const s32 WIN_SHEET_STATE_NONE = -1;  // not in use
const s32 WIN_SHEET_STATE_OPEN = 0;   // the menu opens
const s32 WIN_SHEET_STATE_OPENING = 1;
const s32 WIN_SHEET_STATE_CLOSE = 10;  // the menu closes
const s32 WIN_SHEET_STATE_CLOSING = 11;
const s32 WIN_SHEET_STATE_NEXT = 20;  // turned to from the tab on its left
const s32 WIN_SHEET_STATE_NEXT_TURNING = 21;
const s32 WIN_SHEET_STATE_PREV = 30;  // turned to from the tab on its right
const s32 WIN_SHEET_STATE_PREV_TURNING = 31;
const s32 WIN_SHEET_STATE_AWAY = 40;  // Unknown: a move out that nothing starts
const s32 WIN_SHEET_STATE_AWAY_TURNING = 41;
const s32 WIN_SHEET_STATE_SHOWN = 100;

/** A menu's sheet in the pause menu's stack of sheets. */
struct WinSheet {
    s32 menu;   // the WinMenu on it
    f32 x;      // 0x4
    f32 y;      // 0x8
    s32 state;  // 0xc: WIN_SHEET_STATE_*
    s32 timer;  // 0x10: counts the frames of the move (winRootMain)
};
static_assert(sizeof(WinSheet) == 0x14, "WinSheet layout");
static_assert(offsetof(WinSheet, timer) == 0x10, "WinSheet layout");

/** WinWork::openStep: what winMain is doing. */
const s32 WIN_OPEN_STEP_CLOSED = 0;
const s32 WIN_OPEN_STEP_LOAD = 1;            // waits for the models winOpen loads
const s32 WIN_OPEN_STEP_RUN = 2;             // the menu is open
const s32 WIN_OPEN_STEP_END = 3;             // sets the status bar and lets go of the models
const s32 WIN_OPEN_STEP_CHANGE_PARTY = 100;  // the partner chosen comes out
const s32 WIN_OPEN_STEP_CHANGE_PARTY_RUN = 101;
const s32 WIN_OPEN_STEP_USE_ITEM = 200;  // the item chosen is used up
const s32 WIN_OPEN_STEP_USE_ITEM_END = 201;
const s32 WIN_OPEN_STEP_DIARY = 300;  // the ghost's diary is read (evt_diary)
const s32 WIN_OPEN_STEP_DIARY_END = 301;
const s32 WIN_OPEN_STEP_STOP = 400;  // Unknown: nothing sets it
const s32 WIN_OPEN_STEP_STOPPED = 401;  // on the maps yuu_* the menu goes here instead of opening, and stays

/** WinWork::sortState: the sort window is closed, opening, or taking input. */
const s32 WIN_SORT_STATE_CLOSED = 0;
const s32 WIN_SORT_STATE_OPENING = 1;
const s32 WIN_SORT_STATE_OPEN = 2;

/** WinWork::lectureStep: the presses of R the lecture of the menu wants, then A; it is over when the menu closes. */
const s32 WIN_LECTURE_STEP_R1 = 0;
const s32 WIN_LECTURE_STEP_R2 = 1;
const s32 WIN_LECTURE_STEP_R3 = 2;
const s32 WIN_LECTURE_STEP_A = 3;
const s32 WIN_LECTURE_STEP_CLOSE = 4;
const s32 WIN_LECTURE_STEP_END = 5;
/** WinWork::state. After WIN_STATE_CLOSING comes one more, in which winRootExit waits for the closing animation. */
const s32 WIN_STATE_OPEN = 0;
const s32 WIN_STATE_TABS = 10;       // choosing a tab
const s32 WIN_STATE_MENU = 11;       // a menu has the input: this plus its WinMenu
const s32 WIN_STATE_CLOSE = 20;      // starts the closing
const s32 WIN_STATE_CLOSING = 21;    // waits for the closing animation, then lets the music go on
const s32 WIN_STATE_SHEET_IN = 100;  // Unknown: waits for the tab's sheet; nothing sets it

/** The cursor and the scroll of a list of items of the pause menu's log. */
struct WinListView {
    s32 cursor;
    s32 selected;  // 0x4: the row whose unit plays its selected animation, -1 for none
    s32 top;       // 0x8: the first row shown
    s32 topPrev;   // 0xc
    f32 scroll;    // 0x10
};
static_assert(sizeof(WinListView) == 0x14, "WinListView layout");

/** A letter of the item menu's mail list. */
struct WinMailEntry {
    u8 order;          // its place by arrival
    std::string name;  // 0x8: its name in the mail data
};
static_assert(sizeof(WinMailEntry) == 0x20, "WinMailEntry layout");

/** The mail list, with a conversion to its first letter. */
struct WinMailList : std::vector<WinMailEntry> {
    operator WinMailEntry*() { return data(); }
};

/** An entry of the badge menu's list. */
struct WinBadgeEntry {
    bool have;  // set for every badge the pouch holds
    s32 slot;   // 0x4: its place among the pouch's badges
    s32 id;     // 0x8: the badge's index in the item table
};
static_assert(sizeof(WinBadgeEntry) == 0xc, "WinBadgeEntry layout");
static_assert(offsetof(WinBadgeEntry, id) == 0x8, "WinBadgeEntry layout");

/**
 * The log's art and sound galleries keep one of these for each chapter: where the cursor is and how far the
 * list is scrolled.
 */
struct WinGalleryList {
    s32 cursor;    // the picture or tune under the cursor
    s32 selected;  // 0x4: the button playing its selected animation
    s32 top;       // 0x8: the first row shown
    s32 row;       // 0xc: the row the list scrolls to
    f32 scroll;    // 0x10
    bool settled;  // 0x14: the scroll is within 42 of its row (the sound list)
};
static_assert(sizeof(WinGalleryList) == 0x18, "WinGalleryList layout");

/**
 * A tune of the sound gallery's player: its gallery entry and its place in the chapter's list (the player
 * sorts or shuffles these by play mode).
 */
struct WinSoundTrack {
    wld::fld::data::UIGallerySoundData data;
    s32 index;  // 0x38
};
static_assert(sizeof(WinSoundTrack) == 0x40, "WinSoundTrack layout");

/**
 * The sound gallery player's play modes (WinWork::soundPlayMode): in order, shuffled, in order again, and one
 * tune over and over.
 */
const s32 WIN_SOUND_PLAY_ORDER = 0;
const s32 WIN_SOUND_PLAY_SHUFFLE = 1;
const s32 WIN_SOUND_PLAY_ALL = 2;
const s32 WIN_SOUND_PLAY_REPEAT = 3;

/** The pause menu's work (WindowWork on the GameCube): its keys, tabs and sheets, and each menu's cursors and lists. */
struct WinWork {
    u16 flags;  // WIN_OPEN_DISABLED, WIN_HIDDEN and the others below the class
    u16 pad_2;
    u32 hold;     // 0x4
    // The buttons (WIN_KEY_*) held, pressed this frame and repeating, then the same three for the stick, with the
    // direction buttons counted as its directions.
    u32 trigger;        // 0x8
    u32 triggerRepeat;  // 0xc
    u32 stickHold;      // 0x10
    u32 repeat;         // 0x14
    u32 stickRepeat;    // 0x18

    s32 lectureStep;  // 0x1c: how far the lecture shown by gor_02's script has come
    s32 openPage;     // 0x20
    bool openRequested;
    u8 pad_25[0x28 - 0x25];
    s32 openStep;  // 0x28: WIN_OPEN_STEP_*; from WIN_OPEN_STEP_USE_ITEM on the menu is gone already
    s32 state;     // 0x2c: WIN_STATE_*; a menu's is WIN_STATE_MENU + its WinMenu
    s32 lockCount;  // 0x30
    u8 pad_34[0x38 - 0x34];
    // A work block the menu's exit gives back. Unknown: nothing here takes one.
    wld::WorkBlock* workBlock;  // 0x38
    bool rootStarted;           // 0x40: the first menu has opened (cleared with the work block)
    u8 pad_41[0x44 - 0x41];
    s32 tab;       // 0x44: the open tab
    s32 tabCount;  // 0x48
    u8 pad_4c[0x50 - 0x4c];
    WinTab tabs[6];  // 0x50
    // The menus' sheets, the open one first: a tab change pushes the others back.
    WinSheet sheets[6];  // 0x110
    s32 sortReturnState;  // 0x188: the item menu's state to go back to from the sort window
    u8 pad_18c[0x190 - 0x18c];
    // The explanation line of the menu's front page (winRootMain): its place, its step and the step's frames.
    f32 rootTextX;      // 0x190
    f32 rootTextY;      // 0x194
    s32 rootTextState;  // 0x198: WIN_ROOT_TEXT_STATE_* (win_root.cpp)
    s32 rootTextTimer;  // 0x19c
    s32 menuTextMenu;  // 0x1a0: the menu of the text last set (winExplainSet)
    u8 pad_1a4[0x1a8 - 0x1a4];
    std::string menuText;  // 0x1a8: the text last set, so that the same text is not set again
    s32 menuTextLine;   // 0x1c0: the first line shown of that text
    s32 menuTextLines;  // 0x1c4: its line count plus one
    f32 cursorPosX;  // 0x1c8: where the cursor finger is drawn (winRootMain moves it to cursorX, cursorY)
    f32 cursorPosY;  // 0x1cc
    f32 cursorPosZ;  // 0x1d0: its depth, 160 over the menus and more over their windows
    // Where the menu's cursor finger is to point (-1000, 0 when it is off the screen).
    f32 cursorX;  // 0x1d4
    f32 cursorY;  // 0x1d8
    s32 marioCursor;  // 0x1dc: the Mario menu's cursor place (WIN_MARIO_CURSOR_*)
    // The sort window's place and where it slides to (winSortEntry starts it at x -1000).
    f32 sortX;    // 0x1e0
    f32 sortY;    // 0x1e4
    f32 sortToX;  // 0x1e8
    f32 sortToY;  // 0x1ec
    s32 sortCursor;  // 0x1f0: the chosen button
    s32 sortCount;   // 0x1f4: the buttons of the open kind
    s32 sortState;  // 0x1f8: WIN_SORT_STATE_*
    s32 sortDescending;  // 0x1fc: the sort window's order is last to first
    s32 sortKind;  // 0x200: the list being sorted (WIN_SORT_KIND_*)
    bool sortUsed[8];  // 0x204: by kind, a sort has run since the menu opened
    s32 sortTypes[8];  // 0x20c: by kind, the last sort: its button times two, plus one when descending
    s32 reserved_22c;  // 0x22c: only cleared (winReInit)
    // The Mario menu's work: its state is WIN_MARIO_STATE_*, and the count is how many special moves it shows
    // (winRootMain sets it from the partners that have joined).
    s32 reserved_230;       // 0x230
    s32 marioState;       // 0x234
    s32 reserved_238;   // 0x238
    s32 marioSkillCount;  // 0x23c
    // The controller demo's three moves (UpdateControllerDemos): the step of each and the
    // frames it has waited.
    s32 marioHammerState;   // 0x240
    s32 marioSpinState;     // 0x244
    s32 marioJumpState;     // 0x248
    f32 marioHammerTimer;   // 0x24c
    f32 marioSpinTimer;     // 0x250
    f32 marioJumpTimer;     // 0x254
    s32 partyChanged;  // 0x258: set once a partner was chosen in the party menu
    // The party menu's partners (party ids) in the order of its wheel, and their count.
    s32 partyIds[7];   // 0x25c
    s32 partyEntry;    // 0x278: the entry of the partner under the cursor in the party table
    s32 partyCursor;   // 0x27c
    s32 partyCount;    // 0x280
    f32 partyAngle;    // 0x284: the wheel's turn, and where it is turning to (degrees)
    f32 partyAngleTo;  // 0x288
    s32 reserved_28c[4];  // 0x28c: only cleared (winReInit)
    s32 partyFront;    // 0x29c: the place on the wheel at the front
    f32 partyTimer;    // 0x2a0: frames left before the chosen partner takes over
    s32 partyState;    // 0x2a4: WIN_PARTY_STATE_*
    s32 partySkillCount;  // 0x2a8: the partner's moves shown (its rank plus two)
    s32 partySkill;       // 0x2ac: the move under the cursor
    s32 itemState;       // 0x2b0: WIN_ITEM_STATE_*
    s32 itemList;        // 0x2b4: WIN_ITEM_LIST_*
    s32 itemCursor[2];   // 0x2b8: by item menu list (WIN_ITEM_LIST_ITEM, _KEY)
    s32 itemTop[2];      // 0x2c0
    f32 itemScroll[2];    // 0x2c8: how far each list is scrolled
    f32 itemScrollTo[2];  // 0x2d0: where each list is scrolling to
    s32 lugBook;          // 0x2d8: open Luigi book index (0..4)
    s32 lugBookPages;     // 0x2dc: spread count of the open Luigi book
    s32 lugBookPage;      // 0x2e0: current spread of the open Luigi book
    f32 mailScroll;      // 0x2e4: how far the list is scrolled
    s32 mailCount;       // 0x2e8
    s32 mailSelect;      // 0x2ec
    s32 mailSelected;    // 0x2f0: the mail unit playing its selected animation, -1 for none
    s32 mailCursor;      // 0x2f4
    s32 mailTop;         // 0x2f8
    u8 pad_2fc[0x300 - 0x2fc];
    WinMailList mails;  // 0x300: the mail list
    f32 mailOpenScroll;     // 0x318: scroll of the open letter
    f32 mailOpenScrollTo;   // 0x31c
    f32 mailOpenScrollMax;  // 0x320
    u32 pad_324;
    std::string mailOpenId;  // 0x328: the mail being opened (pouch::PouchData::openMail)
    snd::Handle mailVoice;   // 0x340: the sound of the open mail
    s32 useItem;      // 0x350: the item the item-use window uses (UseItem::m_Item)
    s32 useItemSlot;  // 0x354
    u64 useItemParam;  // 0x358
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
    s32 logState;  // 0xdf0: WIN_LOG_STATE_*
    s32 logMenu;   // 0xdf4: the state to go back to from the sort window
    s32 logCursor;  // 0xdf8: the log's chosen button, two to a row
    s32 logTextCount;  // 0xdfc: the log's buttons made (winLogListMake)
    WinLogText logTexts[8];  // 0xe00
    s32 logMapPlateState;    // 0xf40: WIN_LOG_MAP_PLATE_*
    s32 logMapState;         // 0xf44: WIN_LOG_MAP_STATE_*
    bool logMapOpen;         // 0xf48
    u8 pad_f49[0xf50 - 0xf49];
    std::vector<wld::fld::data::UIMapData> logEntries;  // 0xf50
    u8 pad_f68[0xf70 - 0xf68];
    // The log's map page: the map's scroll (0xf70; winLogMapScrollSet keeps it inside the map),
    // where the zoom moves from and to (0xf80, 0xf90), and the zoom: on, moving, and its time from
    // 0 to 1 (winLogMapZoomMain).
    math::Vec3 logMapScroll;
    math::Vec3 logMapZoomFrom;
    math::Vec3 logMapZoomTo;
    bool logMapZoomed;     // 0xfa0
    bool logMapZooming;    // 0xfa1
    u8 pad_fa2[0xfa4 - 0xfa2];
    f32 logMapZoomTime;    // 0xfa4
    s32 logMapCursor;      // 0xfa8
    s32 stoneCount;        // 0xfac: the crystal stars found (the log's star stone page)
    s32 stoneCursor;       // 0xfb0: the crystal star at the front
    f32 stoneAngle;        // 0xfb4: the stars' turn (degrees), easing to stoneCursor * 360 / 7
    f32 stonePhase;        // 0xfb8: sparkle phase (0..1)
    f32 stoneScales[7];    // 0xfbc: by crystal star; 1 once the page opens
    // The crystal star page's sounds: its choice sound ("SE_SYS_Menu_StarStone_Decide"), then
    // each star's turning sound.
    snd::Handle stoneDecideVoice;  // 0xfd8
    snd::Handle stoneVoices[7];    // 0xfe8
    // The log's lists of badges and recipes: their items by index in the item table.
    s32 logBadgeCount;        // 0x1058
    WinListView logBadgeView;  // 0x105c
    s16 logBadgeIds[0x100];   // 0x1070
    s32 logFoodCount;         // 0x1270
    WinListView logFoodView;  // 0x1274
    s16 logFoodIds[0x100];    // 0x1288
    s32 logEnemyCount;  // 0x1488: the tattle log's enemies (logEnemies' size)
    s32 logEnemyKnown;  // 0x148c: those tattled
    s32 logEnemyCursor;        // 0x1490
    s32 logEnemyTop;           // 0x1494
    std::vector<const MonosiriData*> logEnemies;  // 0x1498: the tattle log's enemies
    s32 memoState;  // 0x14b0: WIN_MEMO_STATE_*
    // The memo's page (0 the request tips, 1 the next goal, 2 the star pieces, 3 the shine
    // sprites), and the scroll of its text: where it is, where it goes and how far each of the
    // two texts can go.
    s32 memoPage;            // 0x14b4
    f32 memoScroll;          // 0x14b8
    f32 memoScrollTo;        // 0x14bc
    f32 memoScrollMax[2];    // 0x14c0
    // How far the star piece and shine sprite windows' texts can scroll.
    f32 memoDetailScrollMax[2];  // 0x14c8
    // The numbers of the star pieces and shine sprites found, as the memo lists name them
    // ("un_starpiece_00" + number, "un_supercoin_00" + number).
    std::vector<std::string> memoStarPieces;  // 0x14d0
    s32 memoStarPieceIndex;   // 0x14e8: the row the star piece list's cursor is on
    s32 memoStarPieceCursor;  // 0x14ec: the selected button of the star piece list
    s32 memoStarPieceTop;     // 0x14f0: the first row shown
    s32 memoStarPieceRow;     // 0x14f4: the row the list scrolls to
    f32 memoStarPieceScroll;  // 0x14f8
    u8 pad_14fc[0x1500 - 0x14fc];
    std::vector<std::string> memoShines;      // 0x1500
    s32 memoShineIndex;   // 0x1518
    s32 memoShineCursor;  // 0x151c: the selected button of the shine sprite list
    s32 memoShineTop;     // 0x1520
    s32 memoShineRow;     // 0x1524
    f32 memoShineScroll;  // 0x1528
    s32 memoTipsPage;     // 0x152c: the page of the request tip shown
    std::string logMessage0;  // 0x1530
    std::string logMessage1;
    std::string logMessage2;
    std::string logMessage3;
    snd::Handle logVoice;     // 0x1590
    // The art and sound galleries: the open page's state (WIN_ART_STATE_* or WIN_SOUND_STATE_*), the
    // entries of the open chapter, and the art gallery's chapter.
    s32 galleryState;  // 0x15a0
    s32 galleryCount;  // 0x15a4
    s32 artChapter;    // 0x15a8
    s32 artSelected;   // 0x15ac: -1 as the art gallery opens
    WinGalleryList artLists[10];  // 0x15b0: by chapter
    // The picture shown: zoomed in, the zoom's time from 0 to 1, where it is moved to (logPos),
    // and its entry.
    bool artZoomed;     // 0x16a0
    u8 pad_16a1[0x16a4 - 0x16a1];
    f32 artZoomTime;    // 0x16a4
    u8 pad_16a8[0x16b0 - 0x16a8];
    math::Vec3 logPos;        // 0x16b0
    const wld::fld::data::UIGalleryArtData* artView;  // 0x16c0
    s32 soundChapter;    // 0x16c8: the sound gallery's open chapter
    WinGalleryList soundLists[10];  // 0x16cc: by chapter
    bool soundNostalgic;  // 0x17bc: the sound gallery lists the nostalgic tunes
    bool soundPaused;    // 0x17bd: the player's tune is paused
    u8 pad_17be[0x17c0 - 0x17be];
    s32 soundPlayMode;   // 0x17c0: WIN_SOUND_PLAY_*
    const WinSoundTrack* soundTrack;  // 0x17c8: the tune playing, or null
    // The player's tunes, in the order of its play mode.
    std::vector<WinSoundTrack> soundTracks;  // 0x17d0
    f32 soundTitleScroll;  // 0x17e8: how far the playing tune's title has scrolled by
    s32 settingCursor;  // 0x17ec: the settings menu's button (WIN_SETTING_*)
    s32 settingState;   // 0x17f0: WIN_SETTING_STATE_*
    s32 settingTitleBackStep;  // 0x17f4: TITLEBACK_STEP_* (src/ui/hud/select_window.cpp)
    Selector* settingSelector;  // 0x17f8
    msg::Handle<msg::Message> message;  // 0x1800
    // The vibration and brightness as their windows opened: the settings are saved when they
    // change (0x1820, 0x1824).
    s32 settingVibeOpen;
    s32 settingBrightOpen;
    s32 reserved_1828;  // 0x1828: only cleared (winReInit)
    s32 useWindows[2];  // 0x182c: the item-use windows (g_CounterEntries), GC useWin
    f32 itemRowHeight;  // 0x1834: how far the item lists scroll for one row
    // [1] is the page on screen, -1 for none (winMenuOut hides it and clears both).
    s32 shownMenus[2];  // 0x1838
};

static_assert(offsetof(WinWork, logMenu) == 0xdf4, "WinWork layout");
static_assert(sizeof(WinWork) == 0x1840, "WinWork layout");
static_assert(offsetof(WinWork, logFoodCount) == 0x1270, "WinWork layout");

/** The pause menu's flags (WinWork::flags). */
const u16 WIN_OPEN_DISABLED = 0x1;      // the menu can't be opened
const u16 WIN_LECTURE_KEY_OFF = 0x800;  // the lecture in gor_02 takes the menu's keys (lectureSetKeyOffFlag)
const u16 WIN_HIDDEN = 0x1000;          // the lecture runs (lectureOn)
const u16 WIN_DIRECT_OPEN = 0x4000;     // the menu opened on a page, not on the tabs (GC: DIRECT_OPEN)
const u16 WIN_CURSOR_HIDDEN = 0x8000;   // the cursor finger is not shown
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) WinWork g_WinWork;

/** The status bar's blinking parts (StatusWork::blink): which parts blink, and for how many frames. */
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

/** The numbers the status bar shows: Mario's, the partner's and the pouch's. */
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
static_assert(offsetof(StatusValues, maxAp) == 0x16, "StatusValues layout");

/** Which unit's HP the status bar shows big (StatusWork::hpMode). */
const s32 STATUS_HP_DEFAULT = 0;
const s32 STATUS_HP_MARIO = 1;
const s32 STATUS_HP_PARTY = 2;

/** The status bar's state (src/ui/hud/status_bar.cpp). */
struct StatusWork {
    u16 flags;  // STATUS_*
    u8 pad_2[0x4 - 0x2];
    f32 slideTime;          // 0x4: 0 when a slide starts
    f32 slideStep;          // 0x8: 16 / slideSpeed opening, 28 / slideSpeed closing
    f32 slidePos;           // 0xc: where the slide is now (copied to slideFrom when one starts)
    f32 slideFrom;          // 0x10
    f32 slideTo;            // 0x14: 1 opening, 0 closing
    // Divides the frames of the bar's slide in and out (1 after a reset).
    f32 slideSpeed;         // 0x18
    u8 pad_1c[0x24 - 0x1c];
    f32 shopAlpha;          // 0x24: set to 1 when a shop's layout opens (badgeshop::UIStart)
    u8 pad_28[0x2c - 0x28];
    f32 shownPos[2];        // 0x2c: x, y of the bar when in (-304, 208 after a reset)
    u8 pad_34[0x3c - 0x34];
    f32 hiddenPos[2];       // 0x3c: x, y of the bar when out (-304, 334 after a reset)
    u8 pad_44[0x4c - 0x44];
    StatusValues shown;     // 0x4c: what the bar shows now
    u8 pad_64[0x70 - 0x64];
    math::Vec3 marioPos;    // 0x70: where Mario stood when the bar last looked
    f32 idleFrames;         // 0x80
    f32 stayFrames;         // 0x84: frames the bar stays in after a change
    // Set when the coin-only bar closed itself, cleared when Mario moves.
    s32 idleStop;           // 0x88
    StatusBlinkWork blink;  // 0x8c
    bool checkClosed;       // 0x98: the bar's end of closing is waited for
    bool coinOnly;          // 0x99: the last change was to the coins alone
    // The coins hit the cap: opens the bar once with STATUS_COIN_MAX.
    bool coinMaxed;         // 0x9a
    bool winStopCheck;      // 0x9b: set by btl::ui::StatusWinStopCheckValue
    s32 hpMode;             // 0x9c: STATUS_HP_*
};
static_assert(offsetof(StatusWork, shown) == 0x4c, "StatusWork layout");
static_assert(offsetof(StatusWork, blink) == 0x8c, "StatusWork layout");
static_assert(sizeof(StatusWork) == 0xa0, "StatusWork layout");
extern __attribute__((visibility("hidden"))) StatusWork g_StatusWork;

/** Reads the numbers the status bar is to show. */
void GetStatusValues(StatusValues* values);

}  // namespace hud
}  // namespace ui
