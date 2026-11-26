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
// Plays the animation `name`_Type_`type` of `model` (0x71004a1ee0).
void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type);

// The name of the sort window's button `index` of `count` (0x71004a17e0).
std::string winSortButtonName(s32 count, s32 index);
// Closes the sort window (0x71004a1ab0); closes it once it is done and says whether it is still
// open (0x71004a1a00).
void winSortClose();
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

}  // namespace hud
}  // namespace ui
