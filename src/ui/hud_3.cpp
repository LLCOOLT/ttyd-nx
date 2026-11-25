// The pause menu's main loop and its item, badge, log and Mario menus (unit ui/hud_3, from
// 0x710049e4b0). The battle data at the end of the unit is in src/wld/btl/data/data.cpp.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "msg/manager.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/qqsort.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace ui {
namespace hud {

namespace {

// Plays a menu sound effect.
inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// The item data of item `id` (an index into the item table), or null when the table is missing.
inline const wld::fld::item::ItemData* GetItemData(s16 id) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[id] : nullptr;
}

// The same from an index held as an int: the names' lookups widen the index in two steps.
inline const wld::fld::item::ItemData* GetItemDataAt(s32 index) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[index] : nullptr;
}

// Orders two items by their kind, first to last.
inline s32 CompareKind(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder > GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder < GetItemData(b)->kindOrder);
}

// Orders two items by their kind, last to first.
inline s32 CompareKindReverse(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder < GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder > GetItemData(b)->kindOrder);
}

}  // namespace

namespace {

// Puts menu `menu`'s layout at the place of a sheet, once it is built.
inline void SetMenuPos(s32 menu, const WinSheet& sheet, f32 z) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        float32x4_t pos = {sheet.x, sheet.y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

// The sound of tab `menu`.
inline const char* GetTabSe(s32 menu) {
    switch (menu) {
    case WIN_MENU_MARIO:
        return "SE_SYS_Menu_Tab_Mario";
    case WIN_MENU_PARTY:
        return "SE_SYS_Menu_Tab_Party";
    case WIN_MENU_ITEM:
        return "SE_SYS_Menu_Tab_Item";
    case WIN_MENU_BADGE:
        return "SE_SYS_Menu_Tab_Badge";
    case WIN_MENU_LOG:
        return "SE_SYS_Menu_Tab_Record";
    default:
        return "SE_SYS_Menu_Tab_Option";
    }
}

// Pushes the sheets back and puts the open tab's on top, `timer` frames from its place; then
// places the two top sheets' menus, flips the sheets with `anim` and plays the tab's sound.
inline void PushSheet(WinWork* wp, s32 timer, const char* anim) {
    for (s32 i = 5; i > 0; i--) {
        wp->sheets[i] = wp->sheets[i - 1];
    }
    WinSheet& top = wp->sheets[0];
    top.timer = timer;
    top.menu = wp->tabs[wp->tab].menu;
    winTabSelect(wp, wp->tabs[wp->tab].menu);
    SetMenuPos(top.menu, top, 0.0f);
    SetMenuPos(wp->sheets[1].menu, wp->sheets[1], -50.0f);
    g_WinModel.m_Common.m_Model->m_Obj->m_AnimSet->play(anim, 0, 0);
    PlayMenuSe(GetTabSe(top.menu));
}

}  // namespace

void winTabPrev(WinWork* wp) {
    if (wp->tab-- <= 0) {
        wp->tab = wp->tabCount - 1;
    }
    PushSheet(wp, 30, "MainMenu_Common_SheetL");
}

void winTabNext(WinWork* wp) {
    wp->tab = wp->tab + 1 >= wp->tabCount ? 0 : wp->tab + 1;
    PushSheet(wp, 20, "MainMenu_Common_SheetR");
}

void winTabInit(WinWork* wp) {
    s32 menu = wp->tabs[wp->tab].menu;
    wp->state = WIN_STATE_MENU + menu;
    switch (menu) {
    case WIN_MENU_MARIO:
        winMarioInit(wp);
        break;
    case WIN_MENU_PARTY:
        winPartyInit(wp);
        break;
    case WIN_MENU_ITEM:
        winItemInit(wp);
        break;
    case WIN_MENU_BADGE:
        winBadgeInit(wp);
        break;
    case WIN_MENU_LOG:
        winLogInit(wp);
        break;
    case WIN_MENU_SETTING:
        winSettingInit(wp);
        break;
    }
}

void winMarioSkillPush(WinWork* wp, s32 cursor) {
    if (cursor >= WIN_MARIO_CURSOR_SKILL) {
        std::string part = "Lct_Sp_Skill" + std::to_string(cursor - WIN_MARIO_CURSOR_SKILL + 1);
        g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Push", 0, true, false, false);
    }
}

s32 winCompKindItem(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindItem2(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindBadge(const void* a, const void* b) {
    return CompareKind(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompKindBadgeReverse(const void* a, const void* b) {
    return CompareKindReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompKindItemReverse(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindItemReverse2(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

namespace {

// Writes the name of item `id` in UTF-8, or nothing when the item has no name.
inline void GetItemName(char* name, s32 size, s32 id) {
    msg::Manager* manager = msg::g_Manager;
    const char* label = GetItemDataAt(static_cast<s16>(id))->labelName;
    if (label != nullptr) {
        u16 text[0x400];
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(name, size, text);
    } else {
        name[0] = '\0';
    }
}

// Orders two items by their names.
inline s32 CompareName(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameA, nameB);
}

// Orders two items by their names, last to first.
inline s32 CompareNameReverse(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameB, nameA);
}

}  // namespace

s32 winCompNameBadge(const void* a, const void* b) {
    return CompareName(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompNameBadgeReverse(const void* a, const void* b) {
    return CompareNameReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

void winSortBadgeListAiueo(WinWork* wp) {
    QQSortCompare compare = winCompNameBadge;
    if (wp->sortDescending != 0) {
        compare = winCompNameBadgeReverse;
    }
    qqsort(wp->badgeEntries, wp->badgeEntryCount, sizeof(wp->badgeEntries[0]), compare);
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

void winSortBadgeListKind(WinWork* wp) {
    QQSortCompare compare = winCompKindBadge;
    if (wp->sortDescending != 0) {
        compare = winCompKindBadgeReverse;
    }
    qqsort(wp->badgeEntries, wp->badgeEntryCount, sizeof(wp->badgeEntries[0]), compare);
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

namespace {

// Sorts a list of items and puts its cursor back at the top.
inline void SortItemList(WinItemList& list, QQSortCompare compare) {
    qqsort(list.ids, list.count, sizeof(list.ids[0]), compare);
    list.cursor = 0;
    list.scroll = 0.0f;
    list.top = 0;
    list.topPrev = 0;
}

}  // namespace

namespace {

// Whether the game's language sorts names by their places in the message sort table instead of
// by their text: Chinese and Korean.
inline bool IsSortTableLanguage() {
    switch (sys::g_Language) {
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return true;
    default:
        return false;
    }
}

}  // namespace

namespace {

// The data of the letter called `name`, or null.
inline const wld::fld::data::UIMailData* FindMailData(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file = g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* data =
        static_cast<const wld::fld::data::UIMailData*>(file->getSymbol("wld::fld::data::s_UIMailData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

// Where a letter's kind puts it in the mail list.
inline u32 MailKindOrder(const wld::fld::data::UIMailData* data) {
    if ((data->flags & wld::fld::data::UI_MAIL_KIND_MASK) != 0) {
        return 0;
    }
    if ((data->flags & wld::fld::data::UI_MAIL_SECOND) != 0) {
        return 1;
    }
    if ((data->flags & wld::fld::data::UI_MAIL_THIRD) != 0) {
        return 2;
    }
    return 3;
}

// Writes a letter's title in UTF-8, or nothing when it has none.
inline void GetMailTitle(char* out, s32 size, const wld::fld::data::UIMailData* data) {
    msg::Manager* manager = msg::g_Manager;
    u16 text[0x400];
    const char* label = data->title;
    if (label != nullptr) {
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(out, size, text);
    } else {
        out[0] = '\0';
    }
}

// The place of a letter's title in the message sort table.
inline u32 MailSortIndex(const wld::fld::data::UIMailData* data) {
    return data->title != nullptr ? msg::g_Manager->getSortIndex(data->title) : 0;
}

}  // namespace

s32 winCompMailName(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    const wld::fld::data::UIMailData* dataA = FindMailData(mailA->name.c_str());
    const wld::fld::data::UIMailData* dataB = FindMailData(mailB->name.c_str());
    u32 kindA = MailKindOrder(dataA);
    u32 kindB = MailKindOrder(dataB);
    if (kindA > kindB) {
        return 1;
    }
    if (kindA < kindB) {
        return -1;
    }
    s32 result;
    if (IsSortTableLanguage()) {
        u32 indexA = MailSortIndex(dataA);
        u32 indexB = MailSortIndex(dataB);
        if (indexA > indexB) {
            return 1;
        }
        result = -(indexA < indexB);
    } else {
        char titleA[0x80];
        char titleB[0x80];
        GetMailTitle(titleA, sizeof(titleA), dataA);
        GetMailTitle(titleB, sizeof(titleB), dataB);
        result = std::strcmp(titleA, titleB);
    }
    if (result != 0) {
        return result;
    }
    if (mailA->order > mailB->order) {
        return 1;
    }
    return -(mailA->order < mailB->order);
}

s32 winCompMailNameReverse(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    const wld::fld::data::UIMailData* dataA = FindMailData(mailA->name.c_str());
    const wld::fld::data::UIMailData* dataB = FindMailData(mailB->name.c_str());
    u32 kindA = MailKindOrder(dataA);
    u32 kindB = MailKindOrder(dataB);
    if (kindA < kindB) {
        return 1;
    }
    if (kindA > kindB) {
        return -1;
    }
    s32 result;
    if (IsSortTableLanguage()) {
        u32 indexA = MailSortIndex(dataA);
        u32 indexB = MailSortIndex(dataB);
        if (indexA < indexB) {
            return 1;
        }
        result = -(indexA > indexB);
    } else {
        char titleA[0x80];
        char titleB[0x80];
        GetMailTitle(titleA, sizeof(titleA), dataA);
        GetMailTitle(titleB, sizeof(titleB), dataB);
        result = std::strcmp(titleB, titleA);
    }
    if (result != 0) {
        return result;
    }
    if (mailA->order < mailB->order) {
        return 1;
    }
    return -(mailA->order > mailB->order);
}

s32 winCompMailOrder(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order > mailB->order) {
        return 1;
    }
    return -(mailA->order < mailB->order);
}

s32 winCompMailOrderReverse(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order < mailB->order) {
        return 1;
    }
    return -(mailA->order > mailB->order);
}

void winSortMailAiueo(WinWork* wp) {
    WinMailEntry* mails = wp->mails;
    QQSortCompare compare = winCompMailName;
    if (wp->sortDescending != 0) {
        compare = winCompMailNameReverse;
    }
    qqsort(mails, wp->mailCount, sizeof(mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

void winSortMailOrder(WinWork* wp) {
    WinMailEntry* mails = wp->mails;
    QQSortCompare compare = winCompMailOrder;
    if (wp->sortDescending != 0) {
        compare = winCompMailOrderReverse;
    }
    qqsort(mails, wp->mailCount, sizeof(mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

namespace {

// Whether badge `a` comes after badge `b` by BP, first to last: more BP, or as much and a later
// kind.
inline bool IsBpAfter(s16 a, s16 b) {
    if (GetItemData(a)->needBp > GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder > GetItemData(b)->kindOrder;
}

// Whether badge `a` comes after badge `b` by BP, last to first.
inline bool IsBpAfterReverse(s16 a, s16 b) {
    if (GetItemData(a)->needBp < GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder < GetItemData(b)->kindOrder;
}

}  // namespace

void winSortBadgeListBp(WinWork* wp) {
    if (wp->sortDescending == 0) {
        for (s32 i = 0; i < wp->badgeEntryCount - 1; i++) {
            for (s32 j = i + 1; j < wp->badgeEntryCount; j++) {
                if (IsBpAfter(wp->badgeEntries[i].id, wp->badgeEntries[j].id)) {
                    std::swap(wp->badgeEntries[i], wp->badgeEntries[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < wp->badgeEntryCount - 1; i++) {
            for (s32 j = i + 1; j < wp->badgeEntryCount; j++) {
                if (IsBpAfterReverse(wp->badgeEntries[i].id, wp->badgeEntries[j].id)) {
                    std::swap(wp->badgeEntries[i], wp->badgeEntries[j]);
                }
            }
        }
    }
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

void winSortLogBadgeBp(WinWork* wp) {
    WinItemList& list = wp->logBadgeList;
    if (wp->sortDescending == 0) {
        for (s32 i = 0; i < list.count - 1; i++) {
            for (s32 j = i + 1; j < list.count; j++) {
                if (IsBpAfter(list.ids[i], list.ids[j])) {
                    std::swap(list.ids[i], list.ids[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < list.count - 1; i++) {
            for (s32 j = i + 1; j < list.count; j++) {
                if (IsBpAfterReverse(list.ids[i], list.ids[j])) {
                    std::swap(list.ids[i], list.ids[j]);
                }
            }
        }
    }
    list.cursor = 0;
    list.scroll = 0.0f;
    list.top = 0;
    list.topPrev = 0;
}

s32 winCompNameItem(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItemReverse(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItem2(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItemReverse2(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

void winSortLogBadgeAiueo(WinWork* wp) {
    bool byTable = IsSortTableLanguage();
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse;
    SortItemList(wp->logBadgeList, wp->sortDescending == 0 ? compare : reverse);
}

void winSortLogFoodAiueo(WinWork* wp) {
    bool byTable = IsSortTableLanguage();
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem2;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse2;
    SortItemList(wp->logFoodList, wp->sortDescending == 0 ? compare : reverse);
}

void winSortLogBadgeKind(WinWork* wp) {
    SortItemList(wp->logBadgeList, wp->sortDescending == 0 ? winCompKindItem : winCompKindItemReverse);
}

void winSortLogFoodKind(WinWork* wp) {
    SortItemList(wp->logFoodList, wp->sortDescending == 0 ? winCompKindItem2 : winCompKindItemReverse2);
}

namespace {

// The pouch's sort type `type`, last to first when the sort window says so.
inline s32 PouchSortType(const WinWork* wp, s32 type) {
    return wp->sortDescending == 0 ? type : type + pouch::POUCH_SORT_REVERSE;
}

// Sorts the pouch's items or important things and rebuilds list `list` of the item menu.
inline void SortItems(WinWork* wp, s32 type, s32 list) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winItemListRefresh(wp);
    wp->itemCursor[list] = 0;
    wp->itemTop[list] = 0;
}

// Sorts the pouch's badges and rebuilds the badge menu's list.
inline void SortBadges(WinWork* wp, s32 type) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winBadgeListRefresh(wp);
    wp->badgeCursor[0] = 0;
    wp->badgeTop[0] = 0;
}

}  // namespace

void winSortItemAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_AIUEO, WIN_ITEM_LIST_ITEM);
}

void winSortItemKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_KIND, WIN_ITEM_LIST_ITEM);
}

void winSortKeyAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_AIUEO, WIN_ITEM_LIST_KEY);
}

void winSortKeyKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_KIND, WIN_ITEM_LIST_KEY);
}

void winSortBadgeAiueo(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_AIUEO);
}

void winSortBadgeKind(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_KIND);
}

void winSortBadgeBp(WinWork* wp) {
    // The badges are sorted twice.
    pouch::g_PouchData->sortItems(PouchSortType(wp, pouch::POUCH_SORT_BADGE_BP));
    SortBadges(wp, pouch::POUCH_SORT_BADGE_BP);
}

void winSortLogEnemyNumber(WinWork* wp) {
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) { return a->no < b->no; });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) { return a->no > b->no; });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

namespace {

// The animation on channel `channel` of `model`.
inline gfx::ModelAnim* GetAnim(BindModel* model, s32 channel) {
    return model->m_Obj->m_AnimSet->m_Anims[channel];
}

// Stops the animation on channel `channel` of `model` at `frame`.
inline void StopAnimAt(BindModel* model, s32 channel, f32 frame) {
    if (GetAnim(model, channel) != nullptr && GetAnim(model, channel)->m_FrameCtrl != nullptr) {
        GetAnim(model, channel)->setFrame(frame);
    }
    if (GetAnim(model, channel) != nullptr) {
        GetAnim(model, channel)->m_Speed = 0.0f;
    }
}

}  // namespace

void winScrollBar(BindModel* model, s32 top, s32 count, s32 visible, std::string name) {
    f32 move = 0.0f;
    f32 ratio = 100.0f;
    if (count != 0 && top < count) {
        s32 moveInt = std::fmin(std::fmax(top * 100.0f / count, 0.0f), 100.0f);
        s32 ratioInt = std::fmin(std::fmax(visible * 100.0f / count, 0.0f), 100.0f);
        if (moveInt + ratioInt > 100 || top + visible >= count) {
            ratioInt = 100 - moveInt;
        }
        move = moveInt;
        ratio = ratioInt;
    }
    model->m_Obj->m_AnimSet->play((name + "_Move").c_str(), 2, 0);
    StopAnimAt(model, 2, move);
    model->m_Obj->m_AnimSet->play((name + "_Ratio").c_str(), 1, 0);
    StopAnimAt(model, 1, ratio);
}

void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type) {
    model->m_Obj->m_AnimSet->play((name + "_Type_" + type).c_str(), 0, 0);
}

namespace {

// The model of menu `menu`'s part on locator `part` (its own model when null), or null.
inline BindModel* FindMenuModel(s32 menu, const char* part) {
    Layer& layer = g_WinModel.m_Menus[menu];
    if (!layer.m_Parts.empty()) {
        if (part == nullptr) {
            return layer.m_Model;
        }
        for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : layer.m_PartModels) {
            if (std::strcmp(part, entry.first->m_Name) == 0) {
                return entry.second;
            }
        }
    }
    return nullptr;
}

}  // namespace

void winMenuScrollBar(WinWork* wp, s32 menu, const char* part, s32 top, s32 count, s32 visible,
                      std::string name) {
    winScrollBar(FindMenuModel(menu, part), top, count, visible, name);
}

std::string winSortButtonName(s32 count, s32 index) {
    return std::string("Lct_Btn") + std::to_string(count) + "_" + std::to_string(index + 1);
}

void winSortClose() {
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        sort->playAnim("Wdw_Sort_Out", 1, false, false, false);
    }
    PlayMenuSe("SE_SYS_Menu_Sort_Out");
}

bool winSortCheck(WinWork* wp) {
    s32 busy = wp->sortBusy;
    if (busy == 0) {
        winSortClose();
    }
    return busy != 0;
}

void winItemCursorSe(s32 list) {
    PlayMenuSe(list == WIN_ITEM_LIST_KEY ? "SE_SYS_Menu_Item_Cursor_KeyItem"
               : list == WIN_ITEM_LIST_MAIL ? "SE_SYS_Menu_Item_Cursor_Mail"
                                             : "SE_SYS_Menu_Item_Cursor_Item");
}

void winItemCursorOutSe() {
    PlayMenuSe("SE_SYS_Menu_Item_Cursor_Out");
}

void winItemSlideSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

void winItemSlideStopSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

void winLogSortSe(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_BADGE:
        PlayMenuSe("SE_SYS_Menu_BadgeList_Sort");
        break;
    case WIN_LOG_ENEMY:
        PlayMenuSe("SE_SYS_Menu_EnemyList_Sort");
        break;
    case WIN_LOG_FOOD:
        PlayMenuSe("SE_SYS_Menu_FoodList_Sort");
        break;
    }
}

void winLogListUpdate(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_BADGE:
        winLogBadgeListUpdate(wp);
        break;
    case WIN_LOG_ENEMY:
        winLogEnemyListUpdate(wp);
        break;
    case WIN_LOG_FOOD:
        winLogFoodListUpdate(wp);
        break;
    }
}

namespace {

// How many items the pouch holds.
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

// The model of the item menu's part on locator `part`, or null before the menu is built.
inline BindModel* GetItemMenuPart(const char* part) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    return menu.m_Parts.empty() ? nullptr : menu.findPartModel(part);
}

}  // namespace

void winItemNumUpdate(WinWork* wp) {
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

void winItemScrollUpdate(WinWork* wp, bool item, bool key, bool mail) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playAnim(item ? "MainMenu_Item_Sub_Item_In" : "MainMenu_Item_Sub_Item_Out", 6, false, false, false);
    menu.playAnim(key ? "MainMenu_Item_Sub_KeyItem_In" : "MainMenu_Item_Sub_KeyItem_Out", 7, false, false,
                  false);
    menu.playAnim(mail ? "MainMenu_Item_Sub_Mail_In" : "MainMenu_Item_Sub_Mail_Out", 8, false, false, false);
    s32 items = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    s32 mails = wp->mailCount;
    s16 keyRows = std::min<s16>(wp->keyCount, WIN_ITEM_UNIT_COUNT) + 1;
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_Item"), wp->itemTop[WIN_ITEM_LIST_ITEM], (items + 1) / 2, 8,
                     name);
    }
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_KeyItem"), wp->itemTop[WIN_ITEM_LIST_KEY], keyRows / 2, 8,
                     name);
    }
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_Mail"), wp->mailTop, mails, 6, name);
    }
    menu.playAnim(item && items > 16 ? "MainMenu_Item_Scroll_Item_In" : "MainMenu_Item_Scroll_Item_Out", 9,
                  false, false, false);
    menu.playAnim(key && keyRows - 1 > 16 ? "MainMenu_Item_Scroll_KeyItem_In" : "MainMenu_Item_Scroll_KeyItem_Out",
                  10, false, false, false);
    menu.playAnim(mail && mails > 6 ? "MainMenu_Item_Scroll_Mail_In" : "MainMenu_Item_Scroll_Mail_Out", 11, false,
                  false, false);
}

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

void winBadgeOnSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_On");
}

void winBadgeOffSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_Off");
}

}  // namespace hud
}  // namespace ui
