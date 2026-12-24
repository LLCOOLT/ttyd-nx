// The pause menu's item menu.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/shapes/text_pane.h"
#include "fake.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/qqsort.h"
#include "sys/system.h"
#include "ui/hud/win_root.h"
#include "ui/hud/items.h"
#include "ui/hud/monosiri.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_texture.h"
#include "gfx/scene_obj.h"

#include "win_menu.h"

namespace ui {
namespace hud {

/** The item menu's cursor sound in list `list`. */
void winItemCursorSe(s32 list) {
    PlayMenuSe(list == WIN_ITEM_LIST_KEY    ? "SE_SYS_Menu_Item_Cursor_KeyItem"
               : list == WIN_ITEM_LIST_MAIL ? "SE_SYS_Menu_Item_Cursor_Mail"
                                            : "SE_SYS_Menu_Item_Cursor_Item");
}

/** The sound of the item menu's cursor leaving a list. */
void winItemCursorOutSe() {
    PlayMenuSe("SE_SYS_Menu_Item_Cursor_Out");
}

/** Plays `se` when the item menu goes from list `from` to another list `to`. */
void winItemSlideSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

/** Plays `se` as the move from list `from` to list `to` ends. */
void winItemSlideStopSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

namespace {

/** How many items the pouch holds. */
inline s32 CountHaveItems() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

/** Shows how many items the pouch holds and can hold: winItemNumUpdate, which winItemListMake repeats. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void UpdateItemNum(WinWork* wp) {
    s32 items = CountHaveItems();
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? pouch::HAVE_ITEM_COUNT : pouch::HAVE_ITEM_COUNT_SMALL;
    s32 free = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 capacity = free + items;
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00", "MainMenuItem_ItemNum01", items, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00_Sdw", "MainMenuItem_ItemNum01", items, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01", "MainMenuItem_ItemNum02", capacity, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01_Sdw", "MainMenuItem_ItemNum02", capacity, 0);
}

}  // namespace

/** Shows how many items the pouch holds and can hold. */
void winItemNumUpdate(WinWork* wp) {
    UpdateItemNum(wp);
}

/** Shows the item menu's tabs (open or not) and its scroll bars. */
void winItemScrollUpdate(WinWork* wp, bool item, bool key, bool mail) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playAnim(item ? "MainMenu_Item_Sub_Item_In" : "MainMenu_Item_Sub_Item_Out", 6, false, false, false);
    menu.playAnim(key ? "MainMenu_Item_Sub_KeyItem_In" : "MainMenu_Item_Sub_KeyItem_Out", 7, false, false,
                  false);
    menu.playAnim(mail ? "MainMenu_Item_Sub_Mail_In" : "MainMenu_Item_Sub_Mail_Out", 8, false, false, false);
    s32 items = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    s32 mails = wp->mailCount;
    s32 itemRows = (items + 1) / 2;
    s32 keys = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
    s32 keyRows = (keys + 1) / 2;
    winMenuScrollBar(wp, WIN_MENU_ITEM, "Lct_Scroll_Item", wp->itemTop[WIN_ITEM_LIST_ITEM], itemRows, 8,
                     "Scroll_L");
    winMenuScrollBar(wp, WIN_MENU_ITEM, "Lct_Scroll_KeyItem", wp->itemTop[WIN_ITEM_LIST_KEY], keyRows, 8,
                     "Scroll_L");
    winMenuScrollBar(wp, WIN_MENU_ITEM, "Lct_Scroll_Mail", wp->mailTop, mails, 6, "Scroll_L");
    bool itemScroll = items > 16;
    bool keyScroll = keys > 16;
    bool mailScroll = mails > 6;
    menu.playAnim(item && itemScroll ? "MainMenu_Item_Scroll_Item_In" : "MainMenu_Item_Scroll_Item_Out", 9,
                  false, false, false);
    menu.playAnim(key && keyScroll ? "MainMenu_Item_Scroll_KeyItem_In" : "MainMenu_Item_Scroll_KeyItem_Out",
                  10, false, false, false);
    menu.playAnim(mail && mailScroll ? "MainMenu_Item_Scroll_Mail_In" : "MainMenu_Item_Scroll_Mail_Out", 11, false,
                  false, false);
}

/** Redraws the item menu's list the sort window goes back to. */
void winSortItemsDone(WinWork* wp) {
    switch (wp->sortReturnState) {
    case WIN_ITEM_STATE_MAIL:
        winMailListUpdate(wp, wp->mailCursor);
        break;
    case WIN_ITEM_STATE_LIST:
        winItemButtonsUpdate(wp, wp->itemList);
        break;
    case WIN_ITEM_STATE_TABS:
        if (wp->itemList == WIN_ITEM_LIST_ITEM) {
            winItemButtonsUpdate(wp, WIN_ITEM_LIST_ITEM);
        } else if (wp->itemList == WIN_ITEM_LIST_MAIL) {
            winMailListUpdate(wp, wp->mailCursor);
        }
        break;
    }
}

/** How many entries list `list` of the item menu has. */
s32 winItemListCount(WinWork* wp, s32 list) {
    switch (list) {
    case WIN_ITEM_LIST_ITEM:
        return std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    case WIN_ITEM_LIST_MAIL:
        return wp->mailCount;
    case WIN_ITEM_LIST_KEY:
        return std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
    default:
        return 0;
    }
}

/** The important things the item menu does not list. */
extern const char* g_HiddenKeyItems[19] = {
    "ITEM_KEY_HAMMER_LV1",
    "ITEM_KEY_KAITEN_HAMMER",
    "ITEM_KEY_HAMMER_LV3",
    "ITEM_KEY_BOOTS_LV1",
    "ITEM_KEY_BOOTS_LV2",
    "ITEM_KEY_BELLOWS",
    "ITEM_KEY_SHIP",
    "ITEM_KEY_ROLL",
    "ITEM_KEY_SLIT",
    "ITEM_KEY_PLANE",
    "ITEM_KEY_TREASURE_MAP",
    "ITEM_KEY_DIAMOND_STAR",
    "ITEM_KEY_EMERALDSTAR",
    "ITEM_KEY_GOLD_STAR",
    "ITEM_KEY_RUBYSTAR",
    "ITEM_KEY_SAPPHIRESTAR",
    "ITEM_KEY_GARNETSTAR",
    "ITEM_KEY_CRYSTAL_STAR",
    "ITEM_KEY_MAIL_RECIEVER",
};

namespace {

/** Whether the item menu leaves the important thing called `name` out. */
inline bool IsHiddenKeyItem(const std::string& name) {
    for (const char* hidden : g_HiddenKeyItems) {
        if (name == hidden) {
            return true;
        }
    }
    return false;
}

}  // namespace

/** Rebuilds the item menu's lists from the pouch. */
void winItemListRefresh(WinWork* wp) {
    wp->keyCount = 0;
    for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
        std::string name = pouch::g_PouchData->keyItems[i];
        if (name != "ITEM_NULL" && !IsHiddenKeyItem(name)) {
            wp->keyIds[wp->keyCount] = GetItemIndex(name.c_str());
            wp->keyCount++;
        }
    }
}

namespace {

/** The index in the item table of the pouch's item in slot `slot`. */
inline s32 GetHaveItemId(s32 slot) {
    std::string name = winHaveItemName(slot);
    return GetItemIndex(name.c_str());
}

}  // namespace

/** The index in the item table of the pouch's item in slot `slot`. */
s32 winItemGetId(s32 slot) {
    return GetHaveItemId(slot);
}

/** Shows which items of the page can be used; key items always look usable. */
// FAKE: weak: its callers still pass `wp`, although nothing here reads it.
__attribute__((weak)) void winItemButtonsUpdate(WinWork* wp, s32 list) {
    if (list == WIN_ITEM_LIST_ITEM) {
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            g_WinModel.m_ItemUnits[WIN_ITEM_LIST_ITEM][i].playAnim(
                GetItemDataAt(GetHaveItemId(i))->statField ? "Btn_Select_Item_Default" : "Btn_Select_Item_Disable",
                0, false, false, false);
        }
    } else {
        Layer* unit = g_WinModel.m_ItemUnits[WIN_ITEM_LIST_KEY];
        for (size_t i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            unit->playAnim("Btn_Select_Item_Default", 0, false, false, false);
            unit++;
        }
    }
}

/** Shows the item menu's lists and explanation as its tab opens. */
void winItemInit(WinWork* wp) {
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_HeldByMenu = true;
    explain->m_Shown = true;
    Layer* unit = g_WinModel.m_ItemUnits[WIN_ITEM_LIST_KEY];
    size_t i = 0;
    do {
        unit->playAnim("Btn_Select_Item_Default", 0, false, false, false);
        unit++;
        i++;
    } while (i < WIN_ITEM_UNIT_COUNT);
    winItemButtonsUpdate(wp, WIN_ITEM_LIST_ITEM);
    std::string label = "";
    f32 scroll = wp->itemRowHeight * static_cast<f32>(wp->itemTop[WIN_ITEM_LIST_ITEM]);
    f32 keyScroll = wp->itemRowHeight * static_cast<f32>(wp->itemTop[WIN_ITEM_LIST_KEY]);
    wp->itemScroll[WIN_ITEM_LIST_ITEM] = wp->itemScrollTo[WIN_ITEM_LIST_ITEM] = scroll;
    wp->itemScroll[WIN_ITEM_LIST_KEY] = wp->itemScrollTo[WIN_ITEM_LIST_KEY] = keyScroll;
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    switch (wp->itemList) {
    case WIN_ITEM_LIST_ITEM:
        label = "msg_menu_mochi_item";
        menu.playAnim("MainMenu_Item_Select_Item", 1, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_KeyItem_Hide", 2, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_Hide", 3, false, false, false);
        if (wp->itemState == WIN_ITEM_STATE_LIST) {
            winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
        }
        break;
    case WIN_ITEM_LIST_KEY:
        label = "msg_menu_mochi_daiji";
        menu.playAnim("MainMenu_Item_Select_KeyItem", 1, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_Hide", 3, false, false, false);
        if (wp->itemState == WIN_ITEM_STATE_LIST) {
            winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
        }
        break;
    case WIN_ITEM_LIST_MAIL:
        label = "msg_mail_receiver";
        menu.playAnim("MainMenu_Item_Select_Mail", 1, false, false, false);
        winMailUnitsUpdate(wp, wp->mailTop);
        break;
    }
    winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                        wp->itemList == WIN_ITEM_LIST_MAIL);
    menu.playAnim(wp->mailCount != 0 ? "MainMenu_Item_Mail_UnLock" : "MainMenu_Item_Mail_Lock", 4, false, false,
                  false);
    s32 unread = 0;
    for (s32 i = 0; i < wp->mailCount; i++) {
        if (pouch::g_PouchData->getMailState(wp->mails[i].name) == pouch::MAIL_RECEIVED) {
            unread++;
        }
    }
    menu.playAnim(unread != 0 ? "MainMenu_Item_Mail_New_On" : "MainMenu_Item_Mail_New_Off", 5, false, false,
                  false);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_Num_New", "MainMenuItem_Btn03_Unread", unread, 0);
    winExplainSet(wp, 0, label.c_str(), "", "", -1);
    wp->useItem = 0;
}

/** Shows button `to` of the open item list as chosen and button `from` as not; -1 for neither. */
void winItemCursorMove(WinWork* wp, s32 from, s32 to) {
    if (from == to) {
        return;
    }
    s32 list = wp->itemList;
    const char* chosen = "Btn_Select_Item_Select";
    const char* plain = "Btn_Select_Item_Default";
    if (list == WIN_ITEM_LIST_ITEM) {
        bool fromUsable = GetItemDataAt(GetHaveItemId(from))->statField;
        if (!GetItemDataAt(GetHaveItemId(to))->statField) {
            chosen = "Btn_Select_Item_DisableSelect";
        }
        if (!fromUsable) {
            plain = "Btn_Select_Item_Disable";
        }
    }
    if (from >= 0) {
        g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][from].playAnim(plain, 0, false, false, false);
    }
    if (to >= 0) {
        g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][to].playAnim(chosen, 0, false, false, false);
    }
}

/** Pushes button `index` of the open item list, as usable or not. */
void winItemPush(WinWork* wp, s32 index, bool usable) {
    s32 list = wp->itemList;
    std::string anim = "Btn_Select_Item_Push";
    if (!usable) {
        anim = "Btn_Select_Item_DisablePush";
    }
    const char* name = anim.c_str();
    // The important things' buttons follow the items' in the layouts.
    Layer* units = g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM];
    units[index].playAnim(name, 0, true, false, false);
}

// ---- The item-use windows ----

struct WinMgrEntry;

/** Whether g_CounterEntries is set up. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) bool g_CounterReady;

namespace {

/** Opens counter window entry `index`, if it is in use. */
inline void OpenCounterEntry(s32 index) {
    CounterEntry& entry = g_CounterEntries[index];
    if (entry.flags & COUNTER_ENTRY_ACTIVE) {
        entry.state = COUNTER_STATE_OPEN;
        entry.timer = 0;
        entry.param = 0;
        entry.text.clear();
    }
}

/** Starts the closing of window entry `index`. */
inline void CloseCounterEntry(s32 index) {
    CounterEntry& entry = g_CounterEntries[index];
    if (entry.flags & COUNTER_ENTRY_ACTIVE) {
        entry.state = COUNTER_STATE_CLOSE;
        entry.timer = 0;
    }
}

/** Sets the priority of window entry `index`. */
inline void SetCounterPriority(s32 index, s32 priority) {
    CounterEntry& entry = g_CounterEntries[index];
    if (entry.flags & COUNTER_ENTRY_ACTIVE) {
        entry.priority = priority;
    }
}

/** Takes a free window entry for `desc` and returns its index. */
inline s32 OpenItemUseWindow(const CounterDesc* desc) {
    // FAKE: the flag is read as a byte and compared with 1, as in OpenCounter.
    s32 count = *reinterpret_cast<const u8*>(&g_CounterReady) == 1 ? COUNTER_ENTRY_COUNT : 0;
    CounterEntry* entry = g_CounterEntries;
    s32 index = 0;
    // Kept (possibly original): the loop is unrolled twice as in the original.
#pragma clang loop unroll_count(2)
    for (; index < count; index++, entry++) {
        if (!(entry->flags & COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = 0;
    entry->timer = 0;
    entry->desc = desc;
    entry->rect[0] = desc->rect[0];
    entry->rect[1] = desc->rect[1];
    entry->rect[2] = desc->rect[2];
    entry->rect[3] = desc->rect[3];
    entry->priority = 0;
    entry->work = nullptr;
    entry->param = 0;
    return index;
}

}  // namespace

static void itemUseDisp(WinMgrEntry* entry);
static void itemUseDisp2(WinMgrEntry* entry);

/** The descriptors of the two item-use windows (one table). */
static CounterDesc s_ItemUseDescs[2] = {
    {0, 0, 8, {-70, 150, 350, 264}, 0xfff0f0f0, nullptr, reinterpret_cast<void (*)(CounterEntry*)>(itemUseDisp)},
    {2, 0, 8, {-280, 145, 200, 50}, 0xff0099ff, nullptr, reinterpret_cast<void (*)(CounterEntry*)>(itemUseDisp2)},
};

/** Opens the item-use window for the chosen item. */
void winItemUseOpen(WinWork* wp) {
    OpenCounterEntry(wp->useWindows[0]);
    OpenCounterEntry(wp->useWindows[1]);
    // g_Manager is read again after each store.
    Manager* manager = g_Manager;
    UseItem* use = manager->m_UseItem;
    use->m_Item = wp->useItem;
    use = manager->m_UseItem;
    use->m_WindowOffset = math::Vec3Static::Zero();
    if (use->m_Window.m_Model != nullptr) {
        use->m_Window.m_Model->m_Translate = vaddq_f32(use->m_Pos, use->m_WindowOffset._v);
    }
    g_Manager->m_UseItem->open(true);
}

/** Closes the item-use window. */
void winItemUseClose(WinWork* wp) {
    CloseCounterEntry(wp->useWindows[0]);
    CloseCounterEntry(wp->useWindows[1]);
    g_Manager->m_UseItem->close();
}

namespace {
inline void SetItemMenuCursorPos(WinWork* wp, f32 x, f32 y);
inline const nn::util::Vector3f& FindLocatorWorldPos(Layer& layer, const char* name);
}  // namespace

/** Makes the item menu's lists as the pause menu opens. */
void winItemListMake(WinWork* wp) {
    wp->itemList = WIN_ITEM_LIST_ITEM;
    wp->itemState = CountHaveItems() > 0 ? WIN_ITEM_STATE_LIST : WIN_ITEM_STATE_TABS;
    wp->itemCursor[0] = wp->itemCursor[1] = 0;
    wp->itemTop[0] = wp->itemTop[1] = 0;

    if (!pouch::g_PouchData->checkItem("ITEM_KEY_MAIL_RECIEVER")) {
        pouch::g_PouchData->getItem("ITEM_KEY_MAIL_RECIEVER");
    }
    s32 mailCount = 0;
    const std::string* mails = pouch::g_PouchData->mails;
    for (s32 i = 0; i < pouch::MAIL_COUNT; i++) {
        if (mails[i] != "") {
            mailCount++;
        }
    }
    wp->mailCount = mailCount;
    wp->mailScroll = 0.0f;
    wp->mailSelect = 0;
    wp->mailSelected = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
    wp->mails.clear();
    wp->sortTypes[WIN_SORT_KIND_MAIL] = 3;  // by arrival, the last first

    for (s32 i = 0; i < wp->mailCount; i++) {
        WinMailEntry entry;
        entry.name = pouch::g_PouchData->mails[wp->mailCount - 1 - i];
        s32 order = pouch::g_PouchData->findMail(entry.name);
        entry.order = static_cast<u8>(order + 1);
        wp->mails.emplace_back(entry);
    }

    wp->useItem = 0;
    winItemListRefresh(wp);
    wp->useWindows[0] = OpenItemUseWindow(&s_ItemUseDescs[0]);
    wp->useWindows[1] = OpenItemUseWindow(&s_ItemUseDescs[1]);
    SetCounterPriority(wp->useWindows[0], -200);
    SetCounterPriority(wp->useWindows[1], -100);

    // Prints the tab button's title on its "Txt_Btn" node and shows it as read.
    // FAKE: used: keeps the captured `wp` an argument of the lambda, although nothing in it reads it.
    auto setTab = [&wp](const std::string& part, const std::string& label) __attribute__((used)) {
        const char* partShort = reinterpret_cast<const char*>(&part) + 1;
        FAKE_VALUE(partShort);
        const u8* partRaw = reinterpret_cast<const u8*>(&part);
        Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
        if (!menu.m_Parts.empty()) {
            const char* p0 = (*partRaw & 1) ? *reinterpret_cast<const char* const*>(partRaw + 16) : partShort;
            UI* ui = menu.findUI(p0, "Txt_Btn");
            if (ui != nullptr) {
                msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
                writer->StartPrint();
                writer->resetCursor();
                msg::PrintLabel(writer, label.c_str());
                writer->EndPrint();
            }
        }
        const char* p1 = (*partRaw & 1) ? *reinterpret_cast<const char* const*>(partRaw + 16) : partShort;
        menu.playPartAnim(p1, "Btn_Item_Default", 0, false, false, false);
        const char* p2 = (*partRaw & 1) ? *reinterpret_cast<const char* const*>(partRaw + 16) : partShort;
        menu.playPartAnim(p2, "Btn_Item_Unread_Off", 1, false, false, false);
    };
    setTab("Lct_Btn_Item", "MainMenuItem_Btn01");
    setTab("Lct_Btn_KeyItem", "MainMenuItem_Btn02");
    setTab("Lct_Btn_Mail", "MainMenuItem_Btn03");

    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playPartAnim("Lct_Scroll_Item", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_KeyItem", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_Mail", "Scroll_L_Type_Mail", 0, false, false, false);
    winMailUnitsSet(wp);
    UpdateItemNum(wp);

    if (!wp->mailOpenId.empty()) {
        wp->itemList = WIN_ITEM_LIST_MAIL;
        wp->itemState = WIN_ITEM_STATE_LETTER_DIRECT;
        menu.playAnim("MainMenu_Item_Bg_KeyItem_In", 2, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_In", 3, false, false, false);
        for (size_t i = 0; i < wp->mails.size(); i++) {
            if (wp->mails[i].name == wp->mailOpenId) {
                wp->mailSelect = static_cast<s32>(i);
            }
        }
        winMailUnitSelect(wp, wp->mailSelect - wp->mailTop + 1);
        // FAKE: subtracted as unsigned numbers, for the original's 32-bit index.
        s32 idx = static_cast<u32>(wp->mailSelect - wp->mailTop) + 1;
        f32 rowStep = std::round(FindLocatorWorldPos(menu, "Lct_Mail01").GetY() -
                                 FindLocatorWorldPos(menu, "Lct_Mail00").GetY());
        f32 rowOffset = static_cast<f32>(idx) * rowStep - rowStep;
        f32 cy = FindLocatorWorldPos(menu, "Lct_Mail00").GetY() + rowOffset;
        SetItemMenuCursorPos(wp, FindLocatorWorldPos(g_WinModel.m_MailUnits[idx], "Lct_C_").GetX(), cy);
        FadeInBehind(141.0f);
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    }
}

/** Places the units of list `list` with its first row at (x, y). */
void winItemDisp(WinWork* wp, s32 list, f32 x, f32 y) {
    s32 count;
    switch (list) {
    case WIN_ITEM_LIST_ITEM:
        count = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
        break;
    case WIN_ITEM_LIST_KEY:
        count = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
        break;
    case WIN_ITEM_LIST_MAIL:
        count = wp->mailCount;
        break;
    default:
        count = 0;
        break;
    }
    (void)x;
    s32 i = 0;
    for (; i < count; i++) {
        s32 row = i / 2;
        s32 id;
        if (list == WIN_ITEM_LIST_ITEM) {
            id = GetHaveItemId(i);
        } else {
            id = wp->keyIds[i];
        }
        f32 scroll = wp->itemScroll[list];
        if (list == WIN_ITEM_LIST_ITEM) {
            (void)GetItemDataAt(id);
        }
        // The rows below the bottom of the screen are not placed.
        if (y + 100.0f - static_cast<f32>(row * 38) - 10.0f + 20.0f + scroll < -240.0f) {
            break;
        }
        // The row height and the column width come from the first three locators of the list.
        math::Vec3 first;
        math::Vec3 second;
        math::Vec3 third;
        if (list == WIN_ITEM_LIST_ITEM) {
            first = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item00", nullptr);
            second = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item01", nullptr);
            third = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item02", nullptr);
        } else {
            first = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem00", nullptr);
            second = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem01", nullptr);
            third = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem02", nullptr);
        }
        f32 rowHeight = first.get_y() - third.get_y();
        if (rowHeight > 0.0f) {
            wp->itemRowHeight = rowHeight;
            math::Vec3 pos((second.get_x() - first.get_x()) * static_cast<f32>(i & 1),
                           scroll + rowHeight * static_cast<f32>(-row), 0.0f);
            winItemListUnitSet(wp, list, i, pos, id);
        }
    }
    // The units past the last item are emptied.
    for (; i < WIN_ITEM_UNIT_COUNT; i++) {
        winItemListUnitSet(wp, list, i, math::Vec3(), 0);
    }
}

namespace {

/** The pages of Luigi's five books, two to an opening, each list ended by null. */
const char* const s_LugBook1Messages[] = {
    "msg_luigi_book1_txt1",
    "msg_luigi_book1_txt2",
    "msg_luigi_book1_txt3",
    "msg_luigi_book1_txt4",
    "msg_luigi_book1_txt5",
    "msg_luigi_book1_txt6",
    "msg_luigi_book1_txt7",
    "msg_luigi_book1_txt8",
    "msg_luigi_book1_txt9",
    "msg_luigi_book1_txt10",
    "msg_luigi_book1_txt11",
    "msg_luigi_book1_txt12",
    nullptr,
};

const char* const s_LugBook2Messages[] = {
    "msg_luigi_book2_txt1",
    "msg_luigi_book2_txt2",
    "msg_luigi_book2_txt3",
    "msg_luigi_book2_txt4",
    "msg_luigi_book2_txt5",
    "msg_luigi_book2_txt6",
    "msg_luigi_book2_txt7",
    "msg_luigi_book2_txt8",
    "msg_luigi_book2_txt9",
    "msg_luigi_book2_txt10",
    "msg_luigi_book2_txt11",
    "msg_luigi_book2_txt12",
    nullptr,
};

const char* const s_LugBook3Messages[] = {
    "msg_luigi_book3_txt1",
    "msg_luigi_book3_txt2",
    "msg_luigi_book3_txt3",
    "msg_luigi_book3_txt4",
    "msg_luigi_book3_txt5",
    "msg_luigi_book3_txt6",
    "msg_luigi_book3_txt7",
    "msg_luigi_book3_txt8",
    "msg_luigi_book3_txt9",
    "msg_luigi_book3_txt10",
    "msg_luigi_book3_txt11",
    "msg_luigi_book3_txt12",
    nullptr,
};

const char* const s_LugBook4Messages[] = {
    "msg_luigi_book4_txt1",
    "msg_luigi_book4_txt2",
    "msg_luigi_book4_txt3",
    "msg_luigi_book4_txt4",
    "msg_luigi_book4_txt5",
    "msg_luigi_book4_txt6",
    "msg_luigi_book4_txt7",
    "msg_luigi_book4_txt8",
    "msg_luigi_book4_txt9",
    "msg_luigi_book4_txt10",
    "msg_luigi_book4_txt11",
    "msg_luigi_book4_txt12",
    nullptr,
};

const char* const s_LugBook5Messages[] = {
    "msg_luigi_book5_txt1",
    "msg_luigi_book5_txt2",
    "msg_luigi_book5_txt3",
    "msg_luigi_book5_txt4",
    "msg_luigi_book5_txt5",
    "msg_luigi_book5_txt6",
    "msg_luigi_book5_txt7",
    "msg_luigi_book5_txt8",
    "msg_luigi_book5_txt9",
    "msg_luigi_book5_txt10",
    "msg_luigi_book5_txt11",
    "msg_luigi_book5_txt12",
    nullptr,
};

const char* const* const s_LugBookMessages[5] = {
    s_LugBook1Messages,
    s_LugBook2Messages,
    s_LugBook3Messages,
    s_LugBook4Messages,
    s_LugBook5Messages,
};

/** Marks the letter `id` as opened, counts the unread ones and updates the mail tab's mark. */
// FAKE: always_inline: used on rare paths of winItemMain too, where the compiler would otherwise call it.
__attribute__((always_inline)) inline void OpenMailAndUpdateUnread(WinWork* wp, const std::string& id) {
    pouch::g_PouchData->openMail(id);
    s32 unread = 0;
    for (s32 i = 0; i < wp->mailCount; i++) {
        if (pouch::g_PouchData->getMailState(wp->mails[i].name) == pouch::MAIL_RECEIVED) {
            unread++;
        }
    }
    g_WinModel.m_Menus[WIN_MENU_ITEM].playAnim(
        unread != 0 ? "MainMenu_Item_Mail_New_On" : "MainMenu_Item_Mail_New_Off", 5, false, false, false);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_Num_New", "MainMenuItem_Btn03_Unread", unread, 0);
}

/** Points the cursor finger at (x, y): winCursorPosSet with its two numbers apart. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SetItemMenuCursorPos(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX != x || wp->cursorY != y) {
        if (__builtin_isnan(x) || __builtin_isnan(y)) {
            return;
        }
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            x = std::fmax(std::min(x, 1920.0f), -1920.0f);
            // As in winCursorPosSet, y is clamped from x.
            y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

/** Stops the animation on channel `channel` of `layer`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void StopBookAnim(Layer* layer, s32 channel) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = 0.0f;
        }
    }
}

/** Shows page `page` of the open Luigi book, and the mark at its end. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SetLugBookPage(WinWork* wp, const s32& page, s32 pages) {
    s32 left = page * 2;
    const char* const* msgs = s_LugBookMessages[wp->lugBook];
    Layer& book = g_WinModel.m_LugBook;
    book.setText("Txt_Body_L", msgs[left], nullptr, -340.0f, 0.0f);
    book.setText("Txt_Body_R", msgs[page * 2 + 1], nullptr, -340.0f, 0.0f);
    book.setText("Txt_Page_L_Num", "Wdw_LUGbook_Page", page * 2 + 1, 0, 0, 0, 0);
    book.setText("Txt_Page_R_Num", "Wdw_LUGbook_Page", page * 2 + 2, 0, 0, 0, 0);
    book.playAnim("Wdw_LUGbook_Page", 1, false, false, false);
    StopBookAnim(&book, 1);
    book.setAnimFrame(1, static_cast<f32>(page));
    book.playAnim(page == pages - 1 ? "Wdw_LUGbook_Closing_On" : "Wdw_LUGbook_Closing_Off", 2, false,
                  false, false);
}

/** Whether the animation on channel `channel` of `layer`'s own model has ended, or there is none. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsItemAnimEnd(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

/** The world position of locator `name` on `layer`, (0, 0, 0) when there is none. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline const nn::util::Vector3f& FindLocatorWorldPos(Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    return locator == nullptr ? nn::util::Vector3f::ConstantZero
                              : static_cast<const nn::util::Vector3f&>(locator->m_WorldPos);
}

}  // namespace

/**
 * One frame of the item menu: choosing a list, in a list, reading a letter, sorting. Returns -2 to close the
 * menu.
 */
s32 winItemMain(WinWork* wp) {
    winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                        wp->itemList == WIN_ITEM_LIST_MAIL);
    switch (wp->itemState) {
    case WIN_ITEM_STATE_TABS: {
        u32 trigger = wp->trigger;
        if ((trigger & WIN_KEY_B) != 0) {
            return -2;
        }
        if ((trigger & WIN_KEY_L) != 0) {
            return -1;
        }
        if ((trigger & WIN_KEY_R) != 0) {
            return 1;
        }
        if ((trigger & WIN_KEY_CLOSE) != 0) {
            return -2;
        }
        s32 list = wp->itemList;
        u32 stick = wp->stickRepeat;
        if ((stick & WIN_KEY_STICK_DOWN) != 0) {
            s32 next = list;
            if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0 || list < WIN_ITEM_LIST_MAIL) {
                next++;
            }
            if (wp->mailCount == 0) {
                if (next >= WIN_ITEM_LIST_MAIL) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_UpStop");
                    next = WIN_ITEM_LIST_ITEM;
                } else if (next < 0) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_Down");
                } else {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_DownStop");
                }
            } else {
                if (next >= 3) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_UpStop");
                    next = WIN_ITEM_LIST_ITEM;
                } else if (next == WIN_ITEM_LIST_MAIL) {
                    winItemSlideSe(WIN_ITEM_LIST_MAIL, list, "SE_SYS_Menu_Item_Slide_DownStop");
                } else {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_Down");
                }
            }
            wp->itemList = next;
        } else if ((stick & WIN_KEY_STICK_UP) != 0) {
            s32 next = list;
            if ((wp->repeat & WIN_KEY_STICK_UP) != 0 || list > WIN_ITEM_LIST_ITEM) {
                next--;
            }
            if (next < 0) {
                next = wp->mailCount != 0 ? WIN_ITEM_LIST_MAIL : WIN_ITEM_LIST_KEY;
                winItemSlideStopSe(next, list, "SE_SYS_Menu_Item_Slide_DownStop");
            } else if (next == 0) {
                winItemSlideStopSe(0, list, "SE_SYS_Menu_Item_Slide_UpStop");
            } else {
                winItemSlideStopSe(next, list, "SE_SYS_Menu_Item_Slide_Up");
            }
            wp->itemList = next;
        } else if ((wp->repeat & WIN_KEY_STICK_RIGHT) != 0) {
            if (winItemListCount(wp, list) != 0) {
                if (wp->itemList == WIN_ITEM_LIST_MAIL) {
                    wp->itemState = WIN_ITEM_STATE_MAIL;
                    winMailUnitSelect(wp, wp->mailSelect - wp->mailTop + 1);
                } else {
                    winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
                    wp->itemState = WIN_ITEM_STATE_LIST;
                }
                winItemCursorSe(wp->itemList);
            }
            break;
        } else if ((trigger & WIN_KEY_X) != 0) {
            winSortEntry(wp,
                         list == WIN_ITEM_LIST_MAIL ? WIN_SORT_KIND_MAIL
                                                    : (list == WIN_ITEM_LIST_KEY ? WIN_SORT_KIND_KEY : WIN_SORT_KIND_ITEM),
                         -310.0f, 150.0f);
            wp->sortReturnState = wp->itemState;
            wp->itemState = WIN_ITEM_STATE_SORT;
            goto update_tabs;
        } else {
            goto update_tabs;
        }

        winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                            wp->itemList == WIN_ITEM_LIST_MAIL);
    update_tabs:
        s32 nextList = wp->itemList;
        if (list != nextList) {
            Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
            switch (nextList) {
            case WIN_ITEM_LIST_ITEM:
                menu.playAnim(list == WIN_ITEM_LIST_KEY ? "MainMenu_Item_Select_KtoI" : "MainMenu_Item_Select_MtoI",
                              1, false, false, false);
                menu.playAnim("MainMenu_Item_Bg_KeyItem_Out", 2, false, false, false);
                menu.playAnim(list == WIN_ITEM_LIST_KEY ? "MainMenu_Item_Bg_Mail_Hide" : "MainMenu_Item_Bg_Mail_Out",
                              3, false, false, false);
                break;
            case WIN_ITEM_LIST_KEY:
                menu.playAnim(list == WIN_ITEM_LIST_ITEM ? "MainMenu_Item_Select_ItoK" : "MainMenu_Item_Select_MtoK",
                              1, false, false, false);
                if (list == WIN_ITEM_LIST_ITEM) {
                    menu.playAnim("MainMenu_Item_Bg_KeyItem_In", 2, false, false, false);
                }
                menu.playAnim(list == WIN_ITEM_LIST_ITEM ? "MainMenu_Item_Bg_Mail_Hide" : "MainMenu_Item_Bg_Mail_Out",
                              3, false, false, false);
                break;
            case WIN_ITEM_LIST_MAIL:
                menu.playAnim(list == WIN_ITEM_LIST_ITEM ? "MainMenu_Item_Select_ItoM" : "MainMenu_Item_Select_KtoM",
                              1, false, false, false);
                if (list == WIN_ITEM_LIST_ITEM) {
                    menu.playAnim("MainMenu_Item_Sub_KeyItem_In", 2, false, false, false);
                }
                menu.playAnim("MainMenu_Item_Bg_Mail_In", 3, false, false, false);
                winMailUnitsUpdate(wp, wp->mailTop);
                break;
            }
        }
        winCursorPosSet(wp, winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_C_Category", nullptr));
        {
            std::string label = "";
            switch (wp->itemList) {
            case WIN_ITEM_LIST_ITEM:
                label = "msg_menu_mochi_item";
                break;
            case WIN_ITEM_LIST_KEY:
                label = "msg_menu_mochi_daiji";
                break;
            case WIN_ITEM_LIST_MAIL:
                label = "msg_mail_receiver";
                break;
            }
            winExplainSet(wp, 0, label.c_str(), "", "", -1);
        }
        break;
    }
    case WIN_ITEM_STATE_LIST: {
        s32 count = 0;
        switch (wp->itemList) {
        case WIN_ITEM_LIST_ITEM:
            count = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
            break;
        case WIN_ITEM_LIST_KEY:
            count = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
            break;
        case WIN_ITEM_LIST_MAIL:
            count = wp->mailCount;
            break;
        }
        s32 list = wp->itemList;
        if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN) {
            u32 stick = wp->stickRepeat;
            if ((stick & WIN_KEY_STICK_LEFT) != 0 && (wp->itemCursor[list] & 1) == 0) {
                winItemCursorMove(wp, wp->itemCursor[list], -1);
                wp->itemState = WIN_ITEM_STATE_TABS;
                winItemCursorOutSe();
                break;
            }
            u32 trigger = wp->trigger;
            if ((trigger & WIN_KEY_A) != 0) {
                if (list == WIN_ITEM_LIST_ITEM) {
                    s32 itemId = winItemGetId(wp->itemCursor[WIN_ITEM_LIST_ITEM]);
                    if (wld::fld::data::GetItemData(itemId)->statField) {
                        wp->useItem = itemId;
                        wp->itemState = WIN_ITEM_STATE_USE;
                        wp->useItemParam = 0;
                        wp->useItemSlot = wp->itemCursor[WIN_ITEM_LIST_ITEM];
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_ITEM], true);
                        snd::se::Play("", "SE_SYS_Menu_Item_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                        winItemUseOpen(wp);
                    } else {
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_ITEM], false);
                        snd::se::Play("", "SE_SYS_Menu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else if (list == WIN_ITEM_LIST_KEY) {
                    s32 itemId = wp->keyIds[wp->itemCursor[WIN_ITEM_LIST_KEY]];
                    if (itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK1")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK2")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK3")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK4")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK5"))) {
                        wp->itemState = WIN_ITEM_STATE_BOOK_IN;
                        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
                        wp->lugBook = itemId - static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK1"));
                        const char* const* msgs = s_LugBookMessages[wp->lugBook];
                        wp->lugBookPages = 0;
                        wp->lugBookPage = 0;
                        while (msgs[wp->lugBookPages] != nullptr) {
                            wp->lugBookPages++;
                        }
                        wp->lugBookPages = (wp->lugBookPages + 1) / 2;
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_KEY], true);
                        winLugBookOpen(wp);
                        Layer& book = g_WinModel.m_LugBook;
                        s32 lugBook = wp->lugBook;
                        s32 page = wp->lugBookPage;
                        s32 left = page * 2;
                        msgs = s_LugBookMessages[lugBook];
                        book.setText("Txt_Body_L", msgs[left], nullptr, -340.0f, 0.0f);
                        book.setText("Txt_Body_R", msgs[page * 2 + 1], nullptr, -340.0f, 0.0f);
                        book.setText("Txt_Page_L_Num", "Wdw_LUGbook_Page", page * 2 + 1, 0, 0, 0, 0);
                        book.setText("Txt_Page_R_Num", "Wdw_LUGbook_Page", page * 2 + 2, 0, 0, 0, 0);
                        book.setText("Txt_Closing",
                                     itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK5"))
                                         ? "Wdw_LUGbook_End"
                                         : "Wdw_LUGbook_Continue");
                        book.playAnim("Wdw_LUGbook_Type", 0, false, false, false);
                        StopBookAnim(&book, 0);
                        book.setAnimFrame(0, static_cast<f32>(lugBook));
                        book.playAnim("Wdw_LUGbook_Page", 1, false, false, false);
                        StopBookAnim(&book, 1);
                        book.setAnimFrame(1, static_cast<f32>(wp->lugBookPage));
                        book.playAnim("Wdw_LUGbook_Closing_Off", 2, false, false, false);
                        snd::se::Play("", "SE_SYS_Menu_Book_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_GHOST_DIARY"))) {
                        wp->useItem = itemId;
                        snd::se::Play("", "SE_SYS_Menu_Decide_Small", snd::Fade(0.0f), 0.0f, 1.0f);
                        return -2;
                    }
                }
            } else if ((stick & (WIN_KEY_STICK_LEFT | WIN_KEY_STICK_RIGHT)) != 0) {
                u32 repeat = wp->repeat;
                s32 prev = wp->itemCursor[list];
                s32 next;
                if ((prev & 1) == 0) {
                    next = prev + 1;
                    if (next < 0 || next >= count) {
                        goto list_ng;
                    }
                    wp->itemCursor[list] = next;
                } else {
                    next = prev - 1;
                    if (next < 0 || next >= count) {
                        goto list_ng;
                    }
                    wp->itemCursor[list] = next;
                    if ((stick & WIN_KEY_STICK_RIGHT) != 0 && (repeat & WIN_KEY_STICK_RIGHT) == 0) {
                        wp->itemCursor[list] = prev;
                        goto list_ng;
                    }
                }
                winItemCursorMove(wp, prev, next);
                snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                goto list_done;
            list_ng:
                if ((wp->repeat & (WIN_KEY_STICK_LEFT | WIN_KEY_STICK_RIGHT)) != 0) {
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            list_done:;
            } else if ((stick & WIN_KEY_STICK_UP) != 0) {
                s32 prev = wp->itemCursor[list];
                s32 next = prev - 2;
                if (next >= 0 && next < count) {
                    wp->itemCursor[list] = next;
                } else if ((wp->repeat & WIN_KEY_STICK_UP) != 0 && count >= 2) {
                    if (prev == 0) {
                        next = ((count - 1) & 1) != 0 ? count - 2 : count - 1;
                        wp->itemCursor[list] = next;
                    } else {
                        next = ((count - 1) & 1) != 0 ? count - 1 : count - 2;
                        wp->itemCursor[list] = next;
                    }
                } else {
                    next = prev;
                }
                s32 row = next / 2;
                if (wp->itemTop[list] > row) {
                    wp->itemTop[list] = row;
                }
                if (wp->itemTop[list] + 7 < row) {
                    wp->itemTop[list] = row - 7;
                }
                if (prev != next) {
                    winItemCursorMove(wp, prev, next);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
                s32 prev = wp->itemCursor[list];
                s32 next = prev + 2;
                if (next >= 0 && next < count) {
                    wp->itemCursor[list] = next;
                } else if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                    next = prev & 1;
                    wp->itemCursor[list] = next;
                } else {
                    next = prev;
                }
                s32 row = next / 2;
                if (wp->itemTop[list] > row) {
                    wp->itemTop[list] = row;
                }
                if (wp->itemTop[list] + 7 < row) {
                    wp->itemTop[list] = row - 7;
                }
                if (prev != next) {
                    winItemCursorMove(wp, prev, next);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((trigger & WIN_KEY_X) != 0) {
                winSortEntry(wp,
                             list == WIN_ITEM_LIST_MAIL
                                 ? WIN_SORT_KIND_MAIL
                                 : (list == WIN_ITEM_LIST_KEY ? WIN_SORT_KIND_KEY : WIN_SORT_KIND_ITEM),
                             -310.0f, 150.0f);
                wp->sortReturnState = wp->itemState;
                wp->itemState = WIN_ITEM_STATE_SORT;
            } else if ((trigger & (WIN_KEY_CLOSE | WIN_KEY_B)) != 0) {
                return -2;
            } else if ((trigger & WIN_KEY_L) != 0) {
                return -1;
            } else if ((trigger & WIN_KEY_R) != 0) {
                return 1;
            }
        }
        wp->itemScrollTo[list] = wp->itemRowHeight * static_cast<f32>(wp->itemTop[list]);
        {
            f32 cx = FindLocatorWorldPos(g_WinModel.m_ItemUnits[list][wp->itemCursor[list]], "Lct_C_").GetX();
            math::Vec3 item00 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item00", nullptr);
            math::Vec3 item02 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item02", nullptr);
            f32 rowStep = item02.get_y() - item00.get_y();
            f32 cy = item00.get_y() + rowStep * static_cast<f32>(wp->itemCursor[list] / 2);
            cy = wp->itemScrollTo[list] + cy;
            SetItemMenuCursorPos(wp, cx, cy);
        }
        s32 itemId = -1;
        if (wp->itemList == WIN_ITEM_LIST_ITEM) {
            itemId = GetHaveItemId(wp->itemCursor[list]);
        } else if (wp->itemList == WIN_ITEM_LIST_KEY) {
            itemId = wp->keyIds[wp->itemCursor[list]];
        }
        if (itemId >= 0) {
            winExplainSet(wp, itemId, GetItemDataAt(itemId)->monosiriLabel, "", "", -1);
        }
        break;
    }
    case WIN_ITEM_STATE_BOOK_IN:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            wp->itemState = WIN_ITEM_STATE_BOOK;
        }
        break;
    case WIN_ITEM_STATE_BOOK:
        if ((wp->trigger & WIN_KEY_B) != 0) {
            wp->itemState = WIN_ITEM_STATE_BOOK_OUT;
            snd::se::Play("", "SE_SYS_Menu_Book_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
        } else if ((wp->trigger & WIN_KEY_CLOSE) != 0) {
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
            return -2;
        } else {
            s32 page = wp->lugBookPage;
            s32 pages = wp->lugBookPages;
            s32 nextPage = page;
            if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
                nextPage = page - 1;
                if (nextPage < 0) {
                    if ((wp->repeat & WIN_KEY_STICK_LEFT) != 0) {
                        snd::se::Play("", "SE_SYS_Menu_Book_Page_Next_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    nextPage = 0;
                }
            } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
                nextPage = page + 1;
                if (nextPage >= pages) {
                    if ((wp->repeat & WIN_KEY_STICK_RIGHT) != 0) {
                        snd::se::Play("", "SE_SYS_Menu_Book_Page_Next_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    nextPage = pages - 1;
                }
            }
            if (page != nextPage) {
                snd::se::Play("", "SE_SYS_Menu_Book_Page_Next", snd::Fade(0.0f), 0.0f, 1.0f);
                SetLugBookPage(wp, nextPage, pages);
                wp->lugBookPage = nextPage;
            }
        }
        break;
    case WIN_ITEM_STATE_BOOK_OUT:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
            wp->itemState = WIN_ITEM_STATE_LIST;
        }
        break;
    case WIN_ITEM_STATE_MAIL: {
        s32 select = wp->mailSelect;
        u32 trigger = wp->trigger;
        u32 stick = wp->stickRepeat;
        if ((trigger & WIN_KEY_A) != 0) {
            if (pouch::g_PouchData->getMailState(wp->mails[select].name) == pouch::MAIL_RECEIVED) {
                OpenMailAndUpdateUnread(wp, wp->mails[wp->mailSelect].name);
            }
            pouch::g_Switch->setGswf("GSWF_EVT_FIRST_MAIL_OPEN", true);
            snd::se::Play("", "SE_SYS_Menu_Mail_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            const wld::fld::data::UIMailData* mail = FindMailData(wp->mails[wp->mailSelect].name.c_str());
            wp->itemState = WIN_ITEM_STATE_LETTER;
            winMailOpen(wp, mail, wp->mailCursor, wp->mailTop, wp->mailSelect);
            wp->mailOpenScroll = wp->mailOpenScrollTo = 0.0f;
            wp->mailOpenScrollMax = winMailScrollMax(wp, mail);
            g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        } else if ((stick & WIN_KEY_STICK_LEFT) != 0) {
            wp->itemState = WIN_ITEM_STATE_TABS;
            PlayMenuSe("SE_SYS_Menu_Item_Cursor_Out");
            winMailUnitSelect(wp, -1);
        } else if ((stick & WIN_KEY_STICK_UP) != 0) {
            if ((wp->repeat & WIN_KEY_STICK_UP) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
            }
            if (wp->mailSelect != 0) {
                wp->mailSelect--;
            } else if ((wp->repeat & WIN_KEY_STICK_UP) != 0) {
                wp->mailSelect = wp->mailCount - 1;
            }
        } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
            if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
            }
            if (wp->mailSelect != wp->mailCount - 1) {
                wp->mailSelect++;
            } else if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                wp->mailSelect = 0;
            }
        } else if ((stick & WIN_KEY_PAD_RIGHT) == 0) {
            if ((trigger & WIN_KEY_X) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
                winSortEntry(wp, WIN_SORT_KIND_MAIL, -310.0f, 150.0f);
                wp->sortReturnState = wp->itemState;
                wp->itemState = WIN_ITEM_STATE_SORT;
                winMailUnitSelect(wp, -1);
            } else if ((trigger & (WIN_KEY_CLOSE | WIN_KEY_B)) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                return -2;
            } else if ((trigger & WIN_KEY_L) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
                return -1;
            } else if ((trigger & WIN_KEY_R) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
                return 1;
            }
        } else {
            s32 mailCount;
            s32 last;
            s32 next;
            if ((wp->repeat & WIN_KEY_PAD_RIGHT) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
                mailCount = wp->mailCount;
                last = mailCount - 1;
                next = wp->mailSelect;
                if (next == last) {
                    wp->mailSelect = 0;
                    goto mail_20_done;
                }
            } else {
                mailCount = wp->mailCount;
                last = mailCount - 1;
                next = select;
                if (select == last) {
                    goto mail_20_done;
                }
            }
            next += 5;
            wp->mailSelect = next;
            if (next >= mailCount) {
                wp->mailSelect = last;
            }
        mail_20_done:;
        }
        if (wp->mailSelect != select) {
            snd::se::Play("", "SE_SYS_Menu_Mail_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            s32 next = wp->mailSelect;
            s32 top = wp->mailTop;
            s32 cursor = wp->mailCursor;
            winMailUnitSelect(wp, std::abs(cursor - top) > 1 ? -1 : next - cursor + 1);
        }
        if (wp->mailSelect < wp->mailTop) {
            wp->mailTop = std::min(wp->mailTop - 1, wp->mailSelect);
        } else if (wp->mailSelect > wp->mailTop + 5) {
            wp->mailTop = (wp->mailSelect > wp->mailTop + 6 ? wp->mailSelect : wp->mailTop + 6) - 5;
        }
        s32 unitIdx = wp->mailSelect - wp->mailTop + 1;
        Layer& itemMenu = g_WinModel.m_Menus[WIN_MENU_ITEM];
        f32 step = std::round(FindLocatorWorldPos(itemMenu, "Lct_Mail01").GetY() -
                              FindLocatorWorldPos(itemMenu, "Lct_Mail00").GetY());
        f32 y = step * static_cast<f32>(unitIdx) - step + FindLocatorWorldPos(itemMenu, "Lct_Mail00").GetY();
        f32 x = FindLocatorWorldPos(g_WinModel.m_MailUnits[unitIdx], "Lct_C_").GetX();
        SetItemMenuCursorPos(wp, x, y);
        if (wp->itemState == WIN_ITEM_STATE_MAIL) {
            g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
        }
        winExplainSet(wp, 0, "msg_mail_receiver", "", "", -1);
        break;
    }
    case WIN_ITEM_STATE_LETTER: {
        f32 prevScroll = wp->mailOpenScroll;
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            if ((wp->stickHold & (WIN_KEY_STICK_UP | WIN_KEY_SUBSTICK_UP)) != 0) {
                wp->mailOpenScrollTo -= 35.0f;
                if (wp->mailOpenScrollTo < 0.0f) {
                    wp->mailOpenScrollTo = 0.0f;
                }
            } else if ((wp->stickHold & (WIN_KEY_STICK_DOWN | WIN_KEY_SUBSTICK_DOWN)) != 0) {
                wp->mailOpenScrollTo += 35.0f;
                if (wp->mailOpenScrollTo > wp->mailOpenScrollMax) {
                    wp->mailOpenScrollTo = wp->mailOpenScrollMax;
                }
            } else if ((wp->trigger & WIN_KEY_B) != 0) {
                snd::se::Play("", "SE_SYS_Menu_Mail_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                wp->itemState = WIN_ITEM_STATE_LETTER_OUT;
                wp->cursorPosX = wp->cursorX;
                wp->cursorPosY = wp->cursorY;
                winMailClose(wp);
                if (wp->mailVoice.isValid()) {
                    snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
                }
                return 0;
            } else if ((wp->trigger & WIN_KEY_CLOSE) != 0) {
                wp->cursorPosX = wp->cursorX;
                wp->cursorPosY = wp->cursorY;
                winMailClose(wp);
                if (wp->mailVoice.isValid()) {
                    snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
                }
                return -2;
            }
        }
        wp->mailOpenScroll = prevScroll + (wp->mailOpenScrollTo - prevScroll) * 0.6f;
        const wld::fld::data::UIMailData* mail = FindMailData(wp->mails[wp->mailSelect].name.c_str());
        winMailScroll(wp, mail, wp->mailOpenScroll);
        if (std::fabs(wp->mailOpenScroll - prevScroll) < 21.0f) {
            wp->mailOpenScroll = wp->mailOpenScrollTo;
            if (wp->mailVoice.isValid()) {
                snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
            }
        } else if (!wp->mailVoice.isValid()) {
            wp->mailVoice = snd::se::Play("", "SE_SYS_Menu_Mail_Scroll_lp", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        break;
    }
    case WIN_ITEM_STATE_LETTER_DIRECT:
        if (IsItemAnimEnd(&g_WinModel.m_Common, 0) && !wp->mailOpenId.empty()) {
            wp->itemState = WIN_ITEM_STATE_LETTER;
            OpenMailAndUpdateUnread(wp, wp->mailOpenId);
            pouch::g_Switch->setGswf("GSWF_EVT_FIRST_MAIL_OPEN", true);
            snd::se::Play("", "SE_SYS_Menu_Mail_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            const wld::fld::data::UIMailData* mail = FindMailData(wp->mailOpenId.c_str());
            winMailOpen(wp, mail, wp->mailCursor, wp->mailTop, wp->mailSelect);
            wp->mailOpenScroll = wp->mailOpenScrollTo = 0.0f;
            wp->mailOpenScrollMax = winMailScrollMax(wp, mail);
            wp->mailOpenId.clear();
        }
        break;
    case WIN_ITEM_STATE_LETTER_OUT:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            wp->itemState = WIN_ITEM_STATE_MAIL;
        }
        break;
    case WIN_ITEM_STATE_USE: {
        UseItem* use = g_Manager->m_UseItem;
        if (use->m_Busy == USE_ITEM_CLOSED) {
            switch (use->m_Result) {
            case USE_ITEM_RESULT_CANCEL:
                wp->itemState = WIN_ITEM_STATE_LIST;
                wp->useItem = 0;
                winItemUseClose(wp);
                break;
            case USE_ITEM_RESULT_CLOSE_MENU:
                wp->useItem = 0;
                winItemUseClose(wp);
                return -2;
            case USE_ITEM_RESULT_USED: {
                pouch::g_PouchData->removeItemIndex(
                    std::string(pouch::g_PouchData->haveItems[wp->useItemSlot]).c_str(), wp->useItemSlot);
                wp->itemState = WIN_ITEM_STATE_LIST;
                wp->useItem = 0;
                s32 count = winItemListCount(wp, wp->itemList);
                if (count == 0) {
                    wp->itemState = WIN_ITEM_STATE_TABS;
                } else if (wp->itemCursor[WIN_ITEM_LIST_ITEM] >= count) {
                    wp->itemCursor[WIN_ITEM_LIST_ITEM] = count - 1;
                }
                winItemButtonsUpdate(wp, wp->itemList);
                if (count > 0) {
                    winItemCursorMove(wp, -1, wp->itemCursor[WIN_ITEM_LIST_ITEM]);
                }
                winItemNumUpdate(wp);
                winItemUseClose(wp);
                wp->itemTop[WIN_ITEM_LIST_ITEM] = std::max(wp->itemCursor[WIN_ITEM_LIST_ITEM] / 2 - 7, 0);
                break;
            }
            }
        }
        break;
    }
    case WIN_ITEM_STATE_SORT:
        if (!winSortCheck(wp)) {
            wp->itemState = wp->sortReturnState;
            if (wp->itemList == WIN_ITEM_LIST_MAIL && wp->mailCursor == wp->mailTop) {
                winMailUnitSelect(wp, wp->mailSelect - wp->mailCursor + 1);
            }
        }
        if ((wp->trigger & WIN_KEY_CLOSE) != 0) {
            winSortClose(wp);
            return -2;
        }
        break;
    }
    winItemWindowClose(wp, false);
    return 0;
}

/** Does nothing: the item-use window draws itself. */
static void itemUseDisp(WinMgrEntry* entry) {}
/** Does nothing: the second item-use window draws itself. */
static void itemUseDisp2(WinMgrEntry* entry) {}

}  // namespace hud
}  // namespace ui
