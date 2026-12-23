#pragma once

// The pause menu's main loop and its item, badge, log and Mario menus (unit ui/hud_3, from
// 0x710049e4b0). Names after the GameCube release's win_* files and the strings the code uses.

#include <string>

#include "types.h"
#include "ui/hud/hud.h"
#include "ui/layer.h"

namespace msg {

// Order two items (by index in the item table) by their names' places in the message sort
// table, first to last and last to first (0x71002a6df0, 0x71002a6ed0; in the msg unit, not
// decompiled yet). The languages without an alphabet sort by them.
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

// The item menu's lists.
const s32 WIN_ITEM_LIST_ITEM = 0;
const s32 WIN_ITEM_LIST_KEY = 1;
const s32 WIN_ITEM_LIST_MAIL = 2;

// The log's lists that can be sorted (WinWork::logMenu).
const s32 WIN_LOG_ENEMY = 2;
const s32 WIN_LOG_BADGE = 4;
const s32 WIN_LOG_FOOD = 6;

// Opens the tab before or after the open one (0x710049e4b0, 0x710049e6b0).
void winTabPrev(WinWork* wp);
void winTabNext(WinWork* wp);
// Shows the tabs' buttons with tab `menu` selected (0x7100480298, src/ui/hud.cpp).
void winTabSelect(WinWork* wp, s32 menu);
// The Mario menu's cursor places from the first special move on (WinWork + 0x1dc; one per
// move, Lct_Sp_Skill1 to 8).
const s32 WIN_MARIO_CURSOR_SKILL = 0x12;
const s32 WIN_MARIO_SKILL_COUNT = 8;
// The weapon (wld::btl::data::g_WeaponTable name) of each special move (0x7100ecc288). Not a const
// array: winMarioDisp reads the entry again after a call.
extern const char* g_MarioSkillWeapons[WIN_MARIO_SKILL_COUNT];

// Pushes the button of the special move under `cursor` (0x71004af180).
void winMarioSkillPush(WinWork* wp, s32 cursor);

// Sets up the menu of the open tab (0x710049e8a0).
void winTabInit(WinWork* wp);
// The party menu (src/ui/hud_2.cpp): its list of partners, made when the pause menu opens
// (0x710049a520); its move buttons put back (0x710049ab40) and moved (0x710049c5c0); its change
// buttons (0x710049aec0); the partners hidden as it closes (0x710049af40); the move picture's
// window out (0x710049b220).
void winPartyListMake(WinWork* wp);
void winPartySkillsReset(WinWork* wp);
void winPartySkillCursor(WinWork* wp, s32 from, s32 to);
void winPartyChangeButtons(WinWork* wp, bool enable);
void winPartyExit(WinWork* wp);
void winPartyAcImgOut();
// The party menu's frame (0x710049b2a0) and its sheet `sheet` drawn (0x710049c7b0); the move
// picture window of move `skill` of party menu entry `entry` (inlined into winPartyMain).
s32 winPartyMain(WinWork* wp);
void winPartyDisp(s32 camera, WinWork* wp, s32 sheet);
void party_skill_guide_disp(s32 entry, s32 skill);

// Set up each menu (0x71004abb80, 0x710049a860, 0x71004b24e0, 0x71004b9d00, 0x71004b64c0,
// 0x7100996790).
void winMarioInit(WinWork* wp);
void winPartyInit(WinWork* wp);
void winItemInit(WinWork* wp);
void winBadgeInit(WinWork* wp);
void winLogInit(WinWork* wp);
void winSettingInit(WinWork* wp);

// The sort window's comparators, by item kind (0x71004a1250, 0x71004a1370, 0x71004a35c0,
// 0x71004a36e0, 0x71004a41c0, 0x71004a48a0).
s32 winCompKindItem(const void* a, const void* b);
s32 winCompKindItem2(const void* a, const void* b);
s32 winCompKindBadge(const void* a, const void* b);
s32 winCompKindBadgeReverse(const void* a, const void* b);
s32 winCompKindItemReverse(const void* a, const void* b);
s32 winCompKindItemReverse2(const void* a, const void* b);

// The sort window's comparators of badges by name, first to last and last to first (0x71004a3340,
// 0x71004a3480).
s32 winCompNameBadge(const void* a, const void* b);
s32 winCompNameBadgeReverse(const void* a, const void* b);
// The sort window's sorts of the badge menu's list by name and by kind (0x71004a2bf0,
// 0x71004a2d80).
void winSortBadgeListAiueo(WinWork* wp);
void winSortBadgeListKind(WinWork* wp);

// The sort window's comparators of items by name, first to last and last to first (0x71004a3f40,
// 0x71004a4080; 0x71004a4620, 0x71004a4760).
s32 winCompNameItem(const void* a, const void* b);
s32 winCompNameItemReverse(const void* a, const void* b);
s32 winCompNameItem2(const void* a, const void* b);
s32 winCompNameItemReverse2(const void* a, const void* b);
// The sort window's comparators of letters by kind then title, and by arrival, first to last
// and last to first (0x71004a5860, 0x71004a5b10, 0x71004a5dc0, 0x71004a5de0).
s32 winCompMailName(const void* a, const void* b);
s32 winCompMailNameReverse(const void* a, const void* b);
s32 winCompMailOrder(const void* a, const void* b);
s32 winCompMailOrderReverse(const void* a, const void* b);
// The sort window's sorts of the mail list by title and by arrival (0x71004a5540, 0x71004a56d0).
void winSortMailAiueo(WinWork* wp);
void winSortMailOrder(WinWork* wp);
// The sort window's sorts by BP of the badge menu's list and of the log's badge list
// (0x71004a2f10, 0x71004a3b40).
void winSortBadgeListBp(WinWork* wp);
void winSortLogBadgeBp(WinWork* wp);
// The sort window's sorts of the log's badge and recipe lists by name (0x71004a3800,
// 0x71004a42e0).
void winSortLogBadgeAiueo(WinWork* wp);
void winSortLogFoodAiueo(WinWork* wp);

// The sort window's sorts of the log's badge and recipe lists by kind (0x71004a39c0,
// 0x71004a44a0).
void winSortLogBadgeKind(WinWork* wp);
void winSortLogFoodKind(WinWork* wp);
// The sort window's sorts of the pouch's items, important things and badges (0x71004a29a0 to
// 0x71004a2b80).
void winSortItemAiueo(WinWork* wp);
void winSortItemKind(WinWork* wp);
void winSortKeyAiueo(WinWork* wp);
void winSortKeyKind(WinWork* wp);
void winSortBadgeAiueo(WinWork* wp);
void winSortBadgeKind(WinWork* wp);
void winSortBadgeBp(WinWork* wp);
// Rebuilds the item menu's lists (0x71004b0b30) and the badge menu's (0x71004b8150) from the
// pouch. Not decompiled yet.
void winItemListRefresh(WinWork* wp);
void winBadgeListRefresh(WinWork* wp);
// Whether badge `index` of badge list `list` shows as disabled, costing more BP than are left
// (0x71004bac50).
bool winBadgeIsDisabled(WinWork* wp, bool list, s32 index);
// Shows the badge list's visible buttons as usable or not (0x71004baab0), and those of list
// `list` (0x71004b9860).
void winBadgeButtonsUpdate(WinWork* wp);
void winBadgeButtonsUpdateList(WinWork* wp, bool list);
// Builds the badge menu's list and puts its cursors back at the top (0x71004b9b10).
void winBadgeListMake(WinWork* wp);
// The badge menu's states (WinWork::badgeState): in the list, the sort window, the badge window.
const s32 WIN_BADGE_STATE_LIST = 10;
const s32 WIN_BADGE_STATE_SORT = 1000;
const s32 WIN_BADGE_STATE_WINDOW = 2000;
// Shows button `to` of badge list `list` as chosen and button `from` as not (0x71004b99f0).
void winBadgeCursorMove(WinWork* wp, bool list, s32 from, s32 to);
// Moves the log's cursor by `dx` columns and `dy` rows to the next button that can be chosen; a
// fresh press (`trigger`) wraps around and plays the refusal sound when nothing moves (0x71004b7390).
void winLogCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger);
// Sorts the tattle log by the place the enemies are found in (0x71004a4a00).
void winSortLogEnemyPlace(WinWork* wp);
// Sorts the tattle log by name (0x71004a5500).
void winSortLogEnemyAiueo(WinWork* wp);
// Sorts the tattle log by number (0x71004a49c0).
void winSortLogEnemyNumber(WinWork* wp);

// Sets the scroll bar `name` of `model` for a list showing `visible` of `count` rows from row
// `top` (0x71004a1b50), the one of the part on locator `part` of menu `menu` (the menu's own
// layout when null; 0x71004a2090).
void winScrollBar(BindModel* model, s32 top, s32 count, s32 visible, std::string name);
void winMenuScrollBar(WinWork* wp, s32 menu, const char* part, s32 top, s32 count, s32 visible,
                      std::string name);
// The model of the part on locator `part` of menu `menu` (the menu's own layout's when null), null
// while that layout is not built. Inlined everywhere in main.
BindModel* winGetMenuModel(WinWork* wp, s32 menu, const char* part);
// Plays the animation `name`_Type_`type` of `model` (0x71004a1ee0).
void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type);

// Closes the sort window (0x71004a1ab0); closes it once it is done and says whether it is still
// open (0x71004a1a00).
void winSortClose(WinWork* wp);
bool winSortCheck(WinWork* wp);

// The index in the item table of the pouch's item in slot `slot` (0x71004b5590).
s32 winItemGetId(s32 slot);
// Pushes button `index` of the open item list, as usable or not (0x71004b56a0).
void winItemPush(WinWork* wp, s32 index, bool usable);

// Shows button `to` of the open item list as chosen and button `from` as not; -1 for neither
// (0x71004b2a60).
void winItemCursorMove(WinWork* wp, s32 from, s32 to);
// Shows the mail list's units from mail `top` (0x710048cec4). Not decompiled yet.
void winMailUnitsUpdate(WinWork* wp, s32 top);
// Shows the messages `label`, `label1` and `label2` in the explanation window for menu `menu`,
// with `needBp` BP shown as needed (none when negative) (0x71004a0fa0).
void winExplainSet(WinWork* wp, s32 menu, const char* label, const char* label1, const char* label2,
                   s32 needBp);

// Shows how many items the pouch holds and can hold (0x71004b0d30).
void winItemNumUpdate(WinWork* wp);
// Sets the text of node `node` of menu `menu` from message `msg` and `value` (0x7100480ff0). Not
// decompiled yet.
void winMenuSetText(WinWork* wp, s32 menu, const char* node, const char* msg, s32 value, s32 value2);

// Shows the item menu's tabs (open or not) and its scroll bars (0x71004b0f00).
void winItemScrollUpdate(WinWork* wp, bool item, bool key, bool mail);
// The item menu's states (WinWork::itemState): choosing a list, in a list, reading the mail.
const s32 WIN_ITEM_STATE_TABS = 0;
const s32 WIN_ITEM_STATE_LIST = 10;
const s32 WIN_ITEM_STATE_MAIL = 200;
// The item menu's state while the sort window is open.
const s32 WIN_ITEM_STATE_SORT = 1000;

// Redraws the item menu's list the sort window goes back to (0x71004b5ca0).
void winSortItemsDone(WinWork* wp);
// Shows each item button of list `list` as usable or not (0x71004b2860) and the mail list from
// mail `cursor` (0x710048df9c). Not decompiled yet.
void winItemButtonsUpdate(WinWork* wp, s32 list);
void winMailListUpdate(WinWork* wp, s32 cursor);
// How many entries list `list` of the item menu has (0x71004b13f0).
s32 winItemListCount(WinWork* wp, s32 list);

// The item menu's sound effects (0x71004b2f80, 0x71004b3010, 0x71004b54b8, 0x71004b5524).
void winItemCursorSe(s32 list);
void winItemCursorOutSe();
void winItemSlideSe(s32 to, s32 from, const char* se);
void winItemSlideStopSe(s32 to, s32 from, const char* se);
// The log's sort sound (0x71004b8030) and the badge menu's (0x71004b8300, 0x71004b8360).
void winLogSortSe(WinWork* wp);
// Redraws the log's open list (0x71004b8120): the tattle log's (0x710099d9d0), the badges'
// (0x71009a1240) or the recipes' (0x71009a12a0; not decompiled yet).
void winLogListUpdate(WinWork* wp);
void winLogEnemyListUpdate(WinWork* wp);
void winLogBadgeListUpdate(WinWork* wp);
void winLogFoodListUpdate(WinWork* wp);
void winBadgeOnSe();
void winBadgeOffSe();

// ---- The pause menu's root, sort window and menu mains (after GC win_root.c and the win_*.c
// of each menu). Main functions return 0 while the menu stays, -2 to close it, -3 to close the
// whole pause menu (winRootMain's caller, 0x710047ec50, tests -2 and -3).

// Runs the pause menu for a frame (0x710049e8f0) and draws its sheets back to front
// (0x71004a0290; `camera` is passed on to each menu's draw).
s32 winRootMain(WinWork* wp);
void winRootDisp(s32 camera, WinWork* wp);

// The pause menu's key bits, as winRootMain passes them to the menus (the GC PAD bits).
const u32 WIN_KEY_PAD_LEFT = 0x1;
const u32 WIN_KEY_A = 0x100;
const u32 WIN_KEY_B = 0x200;
const u32 WIN_KEY_X = 0x400;
const u32 WIN_KEY_STICK_UP = 0x10000;
const u32 WIN_KEY_STICK_DOWN = 0x20000;
const u32 WIN_KEY_STICK_LEFT = 0x40000;
const u32 WIN_KEY_STICK_RIGHT = 0x80000;

// One button of the sort window: its animation, its message and the sort it runs.
struct WinSortData {
    const char* label;              // the button's text: "Wdw_Sort_Btn01", ...
    const char* msg;                // the explanation: "msg_menu_sort_aiueo", ...; null ends a list
    void (*func)(WinWork* wp);
};
// The sort window's buttons of each kind of list (0x7100ed0d38; GC win_root.c sort_data).
const s32 WIN_SORT_KIND_COUNT = 8;
extern const WinSortData* const g_WinSortData[WIN_SORT_KIND_COUNT];

// Opens the sort window over list kind `kind`, sliding in to (x, y) (0x71004a1490), and runs
// it with the buttons pressed `trigger` and held `repeat` (0x71004a21f0).
void winSortEntry(WinWork* wp, s32 kind, f32 x, f32 y);
void winSortMain(WinWork* wp, u32 trigger, u32 repeat);

// The Mario menu (GC win_mario.c): its cursor moved from `from` to `to` (0x71004ac520), the
// controller and move-picture windows put away (0x71004acb10), its frame (0x71004acef0) and its
// sheet `sheet` drawn (0x71004af310).
void winMarioCursorMove(WinWork* wp, s32 from, s32 to);
void winMarioExit(WinWork* wp);
s32 winMarioMain(WinWork* wp);
void winMarioDisp(s32 camera, WinWork* wp, s32 sheet);
// A cursor place of the Mario menu (0x7100ed1068, 0x48 bytes each): the frame of the selection
// frame's animation (MainMenu_MAR_Select) that shows it.
struct WinMarioCursor {
    s32 selectFrame;
    const char* part;     // 0x8: the part the cursor finger points at ("Txt_Lv", ...)
    u8 pad_10[0x30 - 0x10];
    const char* reqItem;  // 0x30: the item the place needs, if any
    const char* explain;  // 0x38: its explanation (winExplainSet)
    u8 next[4];           // 0x40: the place up, down, left and right of it
    u8 pad_44[0x48 - 0x44];
};
static_assert(sizeof(WinMarioCursor) == 0x48, "WinMarioCursor layout");
// Defined with the Mario menu in main (reached directly), not decompiled yet.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const WinMarioCursor g_WinMarioCursors[];
// The Mario menu's cursor place of the special moves' button (Lct_Btn).
const s32 WIN_MARIO_CURSOR_SKILLS = 0x11;

// The item menu (GC win_item.c): its lists made when the pause menu opens (0x71004b14e0), the
// item-use windows opened and closed (0x71004b2da0, 0x71004b2f10), its frame (0x71004b3070) and
// list `list` drawn at (x, y) (0x71004b5810).
void winItemListMake(WinWork* wp);
void winItemUseOpen(WinWork* wp);
void winItemUseClose(WinWork* wp);
s32 winItemMain(WinWork* wp);
void winItemDisp(WinWork* wp, s32 list, f32 x, f32 y);

// The log (GC win_log.c): its pages made when the pause menu opens (0x71004b5d30), its layouts
// hidden as it closes (0x71004b7060), its frame (0x71004b7570) and the scrolling of its open page
// (0x71004b7e70).
void winLogListMake(WinWork* wp);
// The log's pages, by the button that opens them (WinWork::logCursor).
const s32 WIN_LOG_PAGE_STONE = 2;
const s32 WIN_LOG_PAGE_BADGE = 3;
const s32 WIN_LOG_PAGE_MEMO = 4;
const s32 WIN_LOG_PAGE_FOOD = 5;
const s32 WIN_LOG_PAGE_ART = 6;
const s32 WIN_LOG_PAGE_SOUND = 7;
void winLogExit(WinWork* wp);
s32 winLogMain(WinWork* wp);
void winLogMain2(WinWork* wp);
// Places the crystal star page's stars turned to `angle` (0x7100484038), and scrolls a log list
// (0x7100485e78; src/ui/hud.cpp).
void winLogStarStonePlace(WinWork* wp, f32 angle);
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 topPrev, s32 cursor, s32 count,
                      s32 visible, s32 columns);

// The badge menu (GC win_badge.c): the keys of badge list `list` (0x71004b83c0), its frame
// (0x71004ba100) and its sheet `sheet` drawn (0x71004ba7f0).
s32 winBadgeListMain(WinWork* wp, bool list);
s32 winBadgeMain(WinWork* wp);
void winBadgeDisp(s32 camera, WinWork* wp, s32 sheet);
// Places the units of badge list `list` from `offset`, `rowHeight` apart (0x71004bae30).
void winBadgeListDisp(WinWork* wp, bool list, const math::Vec3& offset, f32 rowHeight);

// winGetLocatorPos (0x710047f2d0) is in ui/hud/win_model.h.

// ---- The settings page and the log's pages (src/ui/hud/select_window.cpp, 0x71009936f0 on).

// The settings page: its vibration text (0x71009936f0); the vibration, brightness and title-back
// windows opened (0x7100993800, 0x7100994040, 0x7100994a20); its frame and those of the three
// windows (0x7100994d60, 0x7100995230, 0x71009959b0, 0x7100996110); its texts and cursor reset
// as the pause menu opens (0x7100996650).
void winSettingVibeTextSet(WinWork* wp);
void winSettingVibeOpen(WinWork* wp);
void winSettingBrightOpen(WinWork* wp);
void winSettingTitleBackOpen(WinWork* wp);
s32 winSettingMain(WinWork* wp);
s32 winSettingVibeMain(WinWork* wp);
s32 winSettingBrightMain(WinWork* wp);
s32 winSettingTitleBackMain(WinWork* wp);
void winSettingSetup(WinWork* wp);

// The crystal star page: its stars counted (0x7100997d40), opened (0x7100997e80) and its frame
// (0x7100997fb0).
void winLogStarStoneMake(WinWork* wp);
void winLogStarStoneStart(WinWork* wp);
s32 winLogStarStoneMain(WinWork* wp);
// The map page: the scroll kept in the map (0x7100998350), its frame (0x7100998820), its zoom
// (0x7100999e40), a locator hidden (0x7100999df8), opened (0x710099a140) and its layouts hidden
// (0x710099b3f0).
void winLogMapScrollSet(WinWork* wp, const math::Vec3& pos);
s32 winLogMapMain(WinWork* wp);
s32 winLogMapZoomMain(WinWork* wp);
void winLogMapHideLocator(Layer* layer, const std::string& name);
void winLogMapOpen(WinWork* wp);
void winLogMapExit(WinWork* wp);
// The tattle log: its enemies listed and sorted by number (0x710099bb20), the page opened
// (0x710099bda0), the enemy under the cursor shown (0x710099c470), the cursor's sound
// (0x710099e0b0) and its frame (0x710099e150).
void winLogEnemyListMake(WinWork* wp);
void winLogEnemyPageStart(WinWork* wp);
void winLogEnemyInfoUpdate(WinWork* wp);
void winLogEnemyCursorSe(bool ok);
s32 winLogEnemyListMain(WinWork* wp);
// The badge and recipe lists: the cursor a row down (0x710099f590), the sort window opened
// (0x710099f660), whether an item is a badge of the list (0x710099f740), the lists opened
// (0x71009a0120, 0x71009a0260) and their frames (0x71009a03a0, 0x71009a0af0).
s32 winLogListCursorDown(s32 cursor, s32 count, bool wrap);
void winLogListSortOpen(WinWork* wp, s32 list);
bool winLogBadgeIsListed(const wld::fld::item::ItemData* item);
void winLogBadgeListOpen(WinWork* wp);
void winLogFoodListOpen(WinWork* wp);
s32 winLogBadgeListMain(WinWork* wp);
s32 winLogFoodListMain(WinWork* wp);

// Key items hidden from the menu and select windows (0x7100ed1b88).
extern const char* g_HiddenKeyItems[19];

}  // namespace hud
}  // namespace ui
