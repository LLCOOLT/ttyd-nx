#pragma once

// The pause menu's main loop and its item, badge, log and Mario menus. The names follow the GameCube version's
// win_* files and the strings the code uses.

#include <string>

#include "types.h"
#include "ui/hud/hud.h"
#include "ui/layer.h"

namespace msg {

/**
 * Order two items (by index in the item table) by their names' places in the message sort table, first to
 * last and last to first (in the msg unit). The languages without an alphabet sort by them.
 */
s32 CompareItemSortIndex(const void* a, const void* b);
s32 CompareItemSortIndexReverse(const void* a, const void* b);

}  // namespace msg

namespace wld {
namespace fld {
namespace data {
struct ItemData;
}  // namespace data
namespace item {
using data::ItemData;
}  // namespace item
}  // namespace fld
}  // namespace wld

namespace ui {
namespace hud {

/** The item menu's lists. */
const s32 WIN_ITEM_LIST_ITEM = 0;
const s32 WIN_ITEM_LIST_KEY = 1;
const s32 WIN_ITEM_LIST_MAIL = 2;

/** Opens the tab before or after the open one. */
void winTabPrev(WinWork* wp);
void winTabNext(WinWork* wp);
/** Shows the tabs' buttons with tab `menu` selected (src/ui/hud/win_main.cpp). */
void winTabSelect(WinWork* wp, s32 menu);
/** The Mario menu's cursor places (WinWork::marioCursor), the indices of g_WinMarioCursors. */
const s32 WIN_MARIO_CURSOR_LV = 0;
const s32 WIN_MARIO_CURSOR_RANK = 1;
const s32 WIN_MARIO_CURSOR_HAMMER = 2;
const s32 WIN_MARIO_CURSOR_BOOTS = 3;
const s32 WIN_MARIO_CURSOR_HP = 4;
const s32 WIN_MARIO_CURSOR_FP = 5;
const s32 WIN_MARIO_CURSOR_BP = 6;
const s32 WIN_MARIO_CURSOR_SLIT = 7;         // the curses: ITEM_KEY_SLIT, ITEM_KEY_PLANE, ...
const s32 WIN_MARIO_CURSOR_PLANE = 8;
const s32 WIN_MARIO_CURSOR_SHIP = 9;
const s32 WIN_MARIO_CURSOR_ROLL = 10;
const s32 WIN_MARIO_CURSOR_STAR_POWER = 11;  // needs a special move learned
const s32 WIN_MARIO_CURSOR_MOVES = 12;       // the special moves as a whole; no place leads to it
const s32 WIN_MARIO_CURSOR_STAR_POINT = 13;
const s32 WIN_MARIO_CURSOR_COIN = 14;
const s32 WIN_MARIO_CURSOR_STAR_PIECE = 15;
const s32 WIN_MARIO_CURSOR_SHINE = 16;
const s32 WIN_MARIO_CURSOR_CONTROLS = 17;    // the button (Lct_Btn) that opens the window of the controls
const s32 WIN_MARIO_CURSOR_SKILL = 18;       // the first special move; the other seven follow (Lct_Sp_Skill1 to 8)
const s32 WIN_MARIO_CURSOR_COUNT = 26;
const s32 WIN_MARIO_SKILL_COUNT = 8;
/**
 * The weapon (wld::btl::data::g_WeaponTable name) of each special move. Not a const array: winMarioDisp reads
 * the entry again after a call.
 */
extern const char* g_MarioSkillWeapons[WIN_MARIO_SKILL_COUNT];

/** Pushes the button of the special move under `cursor`. */
void winMarioSkillPush(WinWork* wp, s32 cursor);

/** Sets up the menu of the open tab. */
void winTabInit(WinWork* wp);
/**
 * The party menu (src/ui/hud/win_party.cpp): its list of partners, made when the pause menu opens; its move buttons
 * put back and moved; its change buttons; the partners hidden as it closes; the move picture's window out.
 */
void winPartyListMake(WinWork* wp);
void winPartySkillsReset(WinWork* wp);
void winPartySkillCursor(WinWork* wp, s32 from, s32 to);
void winPartyChangeButtons(WinWork* wp, bool enable);
void winPartyExit(WinWork* wp);
void winPartyAcImgOut();
/**
 * The party menu's frame and its sheet `sheet` drawn; the move picture window of move `skill` of party menu
 * entry `entry` (inlined into winPartyMain).
 */
s32 winPartyMain(WinWork* wp);
/** The party menu's states (WinWork::partyState). */
const s32 WIN_PARTY_STATE_WHEEL = 0;     // choosing a partner on the wheel
const s32 WIN_PARTY_STATE_SKILL = 1;     // choosing one of the partner's moves
const s32 WIN_PARTY_STATE_IMG_IN = 2;    // the window with the move's picture opens
const s32 WIN_PARTY_STATE_IMG = 3;       // it is open
const s32 WIN_PARTY_STATE_IMG_OUT = 4;   // it closes
void winPartyDisp(s32 camera, WinWork* wp, s32 sheet);
void party_skill_guide_disp(s32 entry, s32 skill);

/** Set up each menu. */
void winMarioInit(WinWork* wp);
void winPartyInit(WinWork* wp);
void winItemInit(WinWork* wp);
void winBadgeInit(WinWork* wp);
void winLogInit(WinWork* wp);
void winSettingInit(WinWork* wp);

/** The sort window's comparators, by item kind. */
s32 winCompKindItem(const void* a, const void* b);
s32 winCompKindItem2(const void* a, const void* b);
s32 winCompKindBadge(const void* a, const void* b);
s32 winCompKindBadgeReverse(const void* a, const void* b);
s32 winCompKindItemReverse(const void* a, const void* b);
s32 winCompKindItemReverse2(const void* a, const void* b);

/** The sort window's comparators of badges by name, first to last and last to first. */
s32 winCompNameBadge(const void* a, const void* b);
s32 winCompNameBadgeReverse(const void* a, const void* b);
/** The sort window's sorts of the badge menu's list by name and by kind. */
void winSortBadgeListAiueo(WinWork* wp);
void winSortBadgeListKind(WinWork* wp);

/** The sort window's comparators of items by name, first to last and last to first. */
s32 winCompNameItem(const void* a, const void* b);
s32 winCompNameItemReverse(const void* a, const void* b);
s32 winCompNameItem2(const void* a, const void* b);
s32 winCompNameItemReverse2(const void* a, const void* b);
/**
 * The sort window's comparators of letters by kind then title, and by arrival, first to last and last to
 * first.
 */
s32 winCompMailName(const void* a, const void* b);
s32 winCompMailNameReverse(const void* a, const void* b);
s32 winCompMailOrder(const void* a, const void* b);
s32 winCompMailOrderReverse(const void* a, const void* b);
/** The sort window's sorts of the mail list by title and by arrival. */
void winSortMailAiueo(WinWork* wp);
void winSortMailOrder(WinWork* wp);
/** The sort window's sorts by BP of the badge menu's list and of the log's badge list. */
void winSortBadgeListBp(WinWork* wp);
void winSortLogBadgeBp(WinWork* wp);
/** The sort window's sorts of the log's badge and recipe lists by name. */
void winSortLogBadgeAiueo(WinWork* wp);
void winSortLogFoodAiueo(WinWork* wp);

/** The sort window's sorts of the log's badge and recipe lists by kind. */
void winSortLogBadgeKind(WinWork* wp);
void winSortLogFoodKind(WinWork* wp);
/** The sort window's sorts of the pouch's items, important things and badges. */
void winSortItemAiueo(WinWork* wp);
void winSortItemKind(WinWork* wp);
void winSortKeyAiueo(WinWork* wp);
void winSortKeyKind(WinWork* wp);
void winSortBadgeAiueo(WinWork* wp);
void winSortBadgeKind(WinWork* wp);
void winSortBadgeBp(WinWork* wp);
/** Rebuilds the item menu's lists and the badge menu's from the pouch. */
void winItemListRefresh(WinWork* wp);
void winBadgeListRefresh(WinWork* wp);
/** Whether badge `index` of badge list `list` shows as disabled, costing more BP than are left. */
bool winBadgeIsDisabled(WinWork* wp, bool list, s32 index);
/** Shows the badge list's visible buttons as usable or not, and those of list `list`. */
void winBadgeButtonsUpdate(WinWork* wp);
void winBadgeButtonsUpdateList(WinWork* wp, bool list);
/** Builds the badge menu's list and puts its cursors back at the top. */
void winBadgeListMake(WinWork* wp);
/** The badge menu's states (WinWork::badgeState): in the list, the sort window, the badge window. */
const s32 WIN_BADGE_STATE_LIST = 10;
const s32 WIN_BADGE_STATE_SORT = 1000;
const s32 WIN_BADGE_STATE_WINDOW = 2000;
/** Shows button `to` of badge list `list` as chosen and button `from` as not. */
void winBadgeCursorMove(WinWork* wp, bool list, s32 from, s32 to);
/**
 * Moves the log's cursor by `dx` columns and `dy` rows to the next button that can be chosen; a fresh press
 * (`trigger`) wraps around and plays the refusal sound when nothing moves.
 */
void winLogCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger);
/** Sorts the tattle log by the place the enemies are found in. */
void winSortLogEnemyPlace(WinWork* wp);
/** Sorts the tattle log by name. */
void winSortLogEnemyAiueo(WinWork* wp);
/** Sorts the tattle log by number. */
void winSortLogEnemyNumber(WinWork* wp);

/**
 * Sets the scroll bar `name` of `model` for a list showing `visible` of `count` rows from row `top`, the one
 * of the part on locator `part` of menu `menu` (the menu's own layout when null).
 */
void winScrollBar(BindModel* model, s32 top, s32 count, s32 visible, std::string name);
void winMenuScrollBar(WinWork* wp, s32 menu, const char* part, s32 top, s32 count, s32 visible,
                      std::string name);
/**
 * The model of the part on locator `part` of menu `menu` (the menu's own layout's when null), null while that
 * layout is not built.
 */
BindModel* winGetMenuModel(WinWork* wp, s32 menu, const char* part);
/** Plays the animation `name`_Type_`type` of `model`. */
void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type);

/** Closes the sort window; closes it once it is done and says whether it is still open. */
void winSortClose(WinWork* wp);
bool winSortCheck(WinWork* wp);

/** The index in the item table of the pouch's item in slot `slot`. */
s32 winItemGetId(s32 slot);
/** Pushes button `index` of the open item list, as usable or not. */
void winItemPush(WinWork* wp, s32 index, bool usable);

/** Shows button `to` of the open item list as chosen and button `from` as not; -1 for neither. */
void winItemCursorMove(WinWork* wp, s32 from, s32 to);
/** Shows the mail list's units from mail `top`. */
void winMailUnitsUpdate(WinWork* wp, s32 top);
/**
 * Shows the messages `label`, `label1` and `label2` in the explanation window for menu `menu`, with `needBp`
 * BP shown as needed (none when negative).
 */
void winExplainSet(WinWork* wp, s32 menu, const char* label, const char* label1, const char* label2,
                   s32 needBp);

/** Shows how many items the pouch holds and can hold. */
void winItemNumUpdate(WinWork* wp);
/** Sets the text of node `node` of menu `menu` from message `msg` and `value`. */
void winMenuSetText(WinWork* wp, s32 menu, const char* node, const char* msg, s32 value, s32 value2);

/** Shows the item menu's tabs (open or not) and its scroll bars. */
void winItemScrollUpdate(WinWork* wp, bool item, bool key, bool mail);
/** The item menu's states (WinWork::itemState). */
const s32 WIN_ITEM_STATE_TABS = 0;              // choosing a list
const s32 WIN_ITEM_STATE_LIST = 10;             // in the list of items or of important things
const s32 WIN_ITEM_STATE_BOOK_IN = 100;         // a Luigi book opens
const s32 WIN_ITEM_STATE_BOOK = 101;            // reading it
const s32 WIN_ITEM_STATE_BOOK_OUT = 102;        // it closes
const s32 WIN_ITEM_STATE_MAIL = 200;            // in the list of letters
const s32 WIN_ITEM_STATE_LETTER = 201;          // reading a letter
const s32 WIN_ITEM_STATE_LETTER_DIRECT = 202;   // the menu was opened for the letter mailOpenId
const s32 WIN_ITEM_STATE_LETTER_OUT = 210;      // the letter closes
const s32 WIN_ITEM_STATE_USE = 300;             // the item-use window is open
const s32 WIN_ITEM_STATE_SORT = 1000;           // the sort window is open

/** Redraws the item menu's list the sort window goes back to. */
void winSortItemsDone(WinWork* wp);
/** Shows each item button of list `list` as usable or not and the mail list from mail `cursor`. */
void winItemButtonsUpdate(WinWork* wp, s32 list);
void winMailListUpdate(WinWork* wp, s32 cursor);
/** How many entries list `list` of the item menu has. */
s32 winItemListCount(WinWork* wp, s32 list);

/** The item menu's sound effects. */
void winItemCursorSe(s32 list);
void winItemCursorOutSe();
void winItemSlideSe(s32 to, s32 from, const char* se);
void winItemSlideStopSe(s32 to, s32 from, const char* se);
/** The log's sort sound and the badge menu's. */
void winLogSortSe(WinWork* wp);
/** Redraws the log's open list: the tattle log's, the badges' or the recipes'. */
void winLogListUpdate(WinWork* wp);
void winLogEnemyListUpdate(WinWork* wp);
void winLogBadgeListUpdate(WinWork* wp);
void winLogFoodListUpdate(WinWork* wp);
void winBadgeOnSe();
void winBadgeOffSe();

// ---- The pause menu's root, sort window and menus. The winXxxMain functions run a menu for a frame: they return
// 0 while it stays, -1 and 1 for the tab before and after it and -2 to close the pause menu.

/**
 * Runs the pause menu for a frame: 0 while it is open, then -1, or -2 to change the partner and -3 to use an item.
 * winRootDisp draws its sheets back to front (`camera` is passed on to each menu's draw).
 */
s32 winRootMain(WinWork* wp);
void winRootDisp(s32 camera, WinWork* wp);

/**
 * The pause menu's keys (WinWork::trigger, repeat, stickRepeat and the others), with the bits of the GameCube
 * pad. L and R are the two buttons of each side.
 */
const u32 WIN_KEY_CLOSE = 0x1;  // + and -: closes the whole menu
const u32 WIN_KEY_PAD_LEFT = 0x10;
const u32 WIN_KEY_PAD_RIGHT = 0x20;
const u32 WIN_KEY_PAD_UP = 0x40;
const u32 WIN_KEY_PAD_DOWN = 0x80;
const u32 WIN_KEY_A = 0x100;
const u32 WIN_KEY_B = 0x200;
const u32 WIN_KEY_X = 0x400;
const u32 WIN_KEY_Y = 0x800;
const u32 WIN_KEY_L = 0x5000;  // L or ZL
const u32 WIN_KEY_R = 0xa000;  // R or ZR
const u32 WIN_KEY_L_ONLY = 0x1000;
const u32 WIN_KEY_STICK_UP = 0x10000;
const u32 WIN_KEY_STICK_DOWN = 0x20000;
const u32 WIN_KEY_STICK_LEFT = 0x40000;
const u32 WIN_KEY_STICK_RIGHT = 0x80000;
const u32 WIN_KEY_SUBSTICK_UP = 0x100000;  // the right stick
const u32 WIN_KEY_SUBSTICK_DOWN = 0x200000;

/** One button of the sort window: its animation, its message and the sort it runs. */
struct WinSortData {
    const char* label;              // the button's text: "Wdw_Sort_Btn01", ...
    const char* msg;                // the explanation: "msg_menu_sort_aiueo", ...; null ends a list
    void (*func)(WinWork* wp);
};
/** The lists the sort window sorts (WinWork::sortKind). */
const s32 WIN_SORT_KIND_ITEM = 0;
const s32 WIN_SORT_KIND_KEY = 1;         // the important things
const s32 WIN_SORT_KIND_BADGE = 2;       // the badge menu's list
const s32 WIN_SORT_KIND_BADGE_LIST = 3;  // and its window of the badges worn
const s32 WIN_SORT_KIND_LOG_BADGE = 4;
const s32 WIN_SORT_KIND_LOG_FOOD = 5;
const s32 WIN_SORT_KIND_LOG_ENEMY = 6;
const s32 WIN_SORT_KIND_MAIL = 7;
const s32 WIN_SORT_KIND_COUNT = 8;
/** The sort window's buttons of each kind of list (GC win_root.c sort_data). */
extern const WinSortData* const g_WinSortData[WIN_SORT_KIND_COUNT];

/**
 * Opens the sort window over list kind `kind`, sliding in to (x, y), and runs it with the buttons pressed
 * `trigger` and held `repeat`.
 */
void winSortEntry(WinWork* wp, s32 kind, f32 x, f32 y);
void winSortMain(WinWork* wp, u32 trigger, u32 repeat);

/**
 * The Mario menu (GC win_mario.c): its cursor moved from `from` to `to`, the controller and move-picture
 * windows put away, its frame and its sheet `sheet` drawn.
 */
void winMarioCursorMove(WinWork* wp, s32 from, s32 to);
void winMarioExit(WinWork* wp);
s32 winMarioMain(WinWork* wp);
void winMarioDisp(s32 camera, WinWork* wp, s32 sheet);
/** A cursor place of the Mario menu. */
struct WinMarioCursor {
    s32 selectFrame;      // the frame of the selection's animation (MainMenu_MAR_Select) that shows it
    const char* part;     // 0x8: the part the cursor finger points at ("Txt_Lv", ...)
    u8 pad_10[0x30 - 0x10];  // names of poses, which no code reads
    const char* reqItem;  // 0x30: the item the place needs, if any
    const char* explain;  // 0x38: its explanation (winExplainSet)
    // The place up, down, left and right of it, plus 0x80 where only a new press of the stick goes on.
    u8 next[4];           // 0x40
    u8 pad_44[0x48 - 0x44];
};
static_assert(sizeof(WinMarioCursor) == 0x48, "WinMarioCursor layout");
/**
 * The Mario menu's cursor places, by WIN_MARIO_CURSOR_*. No source file defines the table yet: the build takes it
 * from the original game (`direct` in data/lto_symbols.txt).
 */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) const WinMarioCursor g_WinMarioCursors[];

/**
 * The item menu (GC win_item.c): its lists made when the pause menu opens, the item-use windows opened and
 * closed, its frame and list `list` drawn at (x, y).
 */
void winItemListMake(WinWork* wp);
void winItemUseOpen(WinWork* wp);
void winItemUseClose(WinWork* wp);
s32 winItemMain(WinWork* wp);
void winItemDisp(WinWork* wp, s32 list, f32 x, f32 y);

/**
 * The log (GC win_log.c): its pages made when the pause menu opens, its layouts hidden as it closes, its
 * frame and the scrolling of its open page.
 */
void winLogListMake(WinWork* wp);
/** The log's pages, by the button that opens them (WinWork::logCursor). */
const s32 WIN_LOG_PAGE_MAP = 0;
const s32 WIN_LOG_PAGE_ENEMY = 1;
const s32 WIN_LOG_PAGE_STONE = 2;
const s32 WIN_LOG_PAGE_BADGE = 3;
const s32 WIN_LOG_PAGE_MEMO = 4;
const s32 WIN_LOG_PAGE_FOOD = 5;
const s32 WIN_LOG_PAGE_ART = 6;
const s32 WIN_LOG_PAGE_SOUND = 7;
/** The log's states (WinWork::logState): choosing a page, or the page that is open. */
const s32 WIN_LOG_STATE_PAGES = 0;
const s32 WIN_LOG_STATE_MAP = 1;
const s32 WIN_LOG_STATE_ENEMY = 2;
const s32 WIN_LOG_STATE_STONE = 3;
const s32 WIN_LOG_STATE_BADGE = 4;
const s32 WIN_LOG_STATE_MEMO = 5;
const s32 WIN_LOG_STATE_FOOD = 6;
const s32 WIN_LOG_STATE_ART = 7;
const s32 WIN_LOG_STATE_SOUND = 8;
const s32 WIN_LOG_STATE_LIST_SORT = 9;    // the sort window over the badge or recipe list
const s32 WIN_LOG_STATE_ENEMY_SORT = 10;  // the sort window over the tattle log's list
const s32 WIN_LOG_STATE_PUSH = 11;        // the chosen page's button is pressed
const s32 WIN_LOG_STATE_CLOSING = 12;     // the page's window closes
/** The map page's states (WinWork::logMapState). */
const s32 WIN_LOG_MAP_STATE_MOVE = 0;  // the cursor moves over the map
const s32 WIN_LOG_MAP_STATE_ZOOM = 1;  // it zooms in or out
/** The plate with the name of the map's place (WinWork::logMapPlateState). */
const s32 WIN_LOG_MAP_PLATE_OUT = 0;
const s32 WIN_LOG_MAP_PLATE_COMING_IN = 1;
const s32 WIN_LOG_MAP_PLATE_IN = 2;
const s32 WIN_LOG_MAP_PLATE_GOING_OUT = 3;
/** The memo page's states (WinWork::memoState). */
const s32 WIN_MEMO_STATE_PAGE = 0;    // turning its pages
const s32 WIN_MEMO_STATE_LIST = 1;    // in the list of star pieces or shine sprites
const s32 WIN_MEMO_STATE_DETAIL = 2;  // the window of one of them
/** The art gallery's states (WinWork::galleryState). */
const s32 WIN_ART_STATE_CHAPTER = 0;  // choosing a chapter
const s32 WIN_ART_STATE_LOAD = 1;     // the chapter's pictures load
const s32 WIN_ART_STATE_LIST = 2;
const s32 WIN_ART_STATE_VIEW = 3;  // a picture is shown
const s32 WIN_ART_STATE_ZOOM = 4;  // it zooms in or out
/** The sound gallery's states (WinWork::galleryState). */
const s32 WIN_SOUND_STATE_CHAPTER = 0;  // choosing a chapter
const s32 WIN_SOUND_STATE_LIST = 1;
void winLogExit(WinWork* wp);
s32 winLogMain(WinWork* wp);
void winLogMain2(WinWork* wp);
/** Places the crystal star page's stars turned to `angle`, and scrolls a log list (src/ui/hud/win_main.cpp). */
void winLogStarStonePlace(WinWork* wp, f32 angle);
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 topPrev, s32 cursor, s32 count,
                      s32 visible, s32 columns);

/** The badge menu (GC win_badge.c): the keys of badge list `list`, its frame and its sheet `sheet` drawn. */
s32 winBadgeListMain(WinWork* wp, bool list);
s32 winBadgeMain(WinWork* wp);
void winBadgeDisp(s32 camera, WinWork* wp, s32 sheet);
/** Places the units of badge list `list` from `offset`, `rowHeight` apart. */
void winBadgeListDisp(WinWork* wp, bool list, const math::Vec3& offset, f32 rowHeight);

// winGetLocatorPos is in ui/hud/win_model.h.

// ---- The settings page and the log's pages (src/ui/hud/select_window.cpp).

/** The settings page's states (WinWork::settingState): choosing a button, or the button's window is open. */
const s32 WIN_SETTING_STATE_PAGE = 0;
const s32 WIN_SETTING_STATE_VIBE = 1;
const s32 WIN_SETTING_STATE_BRIGHT = 2;
const s32 WIN_SETTING_STATE_TITLEBACK = 3;

/**
 * The settings page: its vibration text; the vibration, brightness and title-back windows opened; its frame
 * and those of the three windows; its texts and cursor reset as the pause menu opens.
 */
void winSettingVibeTextSet(WinWork* wp);
void winSettingVibeOpen(WinWork* wp);
void winSettingBrightOpen(WinWork* wp);
void winSettingTitleBackOpen(WinWork* wp);
s32 winSettingMain(WinWork* wp);
s32 winSettingVibeMain(WinWork* wp);
s32 winSettingBrightMain(WinWork* wp);
s32 winSettingTitleBackMain(WinWork* wp);
void winSettingSetup(WinWork* wp);

/** The crystal star page: its stars counted, opened and its frame. */
void winLogStarStoneMake(WinWork* wp);
void winLogStarStoneStart(WinWork* wp);
s32 winLogStarStoneMain(WinWork* wp);
/**
 * The map page: the scroll kept in the map, its frame, its zoom, a locator hidden, opened and its layouts
 * hidden.
 */
void winLogMapScrollSet(WinWork* wp, const math::Vec3& pos);
s32 winLogMapMain(WinWork* wp);
s32 winLogMapZoomMain(WinWork* wp);
void winLogMapHideLocator(Layer* layer, const std::string& name);
void winLogMapOpen(WinWork* wp);
void winLogMapExit(WinWork* wp);
/**
 * The tattle log: its enemies listed and sorted by number, the page opened, the enemy under the cursor shown,
 * the cursor's sound and its frame.
 */
void winLogEnemyListMake(WinWork* wp);
void winLogEnemyPageStart(WinWork* wp);
void winLogEnemyInfoUpdate(WinWork* wp);
void winLogEnemyCursorSe(bool ok);
s32 winLogEnemyListMain(WinWork* wp);
/**
 * The badge and recipe lists: the cursor a row down, the sort window opened, whether an item is a badge of
 * the list, the lists opened and their frames.
 */
s32 winLogListCursorDown(s32 cursor, s32 count, bool wrap);
void winLogListSortOpen(WinWork* wp, s32 list);
bool winLogBadgeIsListed(const wld::fld::item::ItemData* item);
void winLogBadgeListOpen(WinWork* wp);
void winLogFoodListOpen(WinWork* wp);
s32 winLogBadgeListMain(WinWork* wp);
s32 winLogFoodListMain(WinWork* wp);

/** Key items hidden from the menu and select windows. */
extern const char* g_HiddenKeyItems[19];

}  // namespace hud
}  // namespace ui
