// The script namespace `window`: the select window (ui::hud::SelectWindow) and the HUD counters.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "ui/hud/select_window.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"

#define HIDDEN __attribute__((visibility("hidden")))

using pouch::g_PouchData;

HIDDEN as::string ItemSelect(CScriptArray* array);

HIDDEN void ItemSelect_Create(CScriptArray& array);

static void SelectWindowSetArg(s32 arg) {
    ui::g_Manager->m_SelectWindow->m_Arg = arg;
    as::Context::current()->done();
}

static void SelectWindowSetArgTitle(const as::string& title) {
    ui::hud::SelectWindow* window = ui::g_Manager->m_SelectWindow;
    window->setArgTitle(title.c_str());
    as::Context::current()->done();
}

HIDDEN void SelectWindowChangeType(s32 type);

static s32 SelectWindowGetCursor() {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Work->cursor;
}

HIDDEN void ItemSelectIndex_Create(u64& work, s32 type);

HIDDEN void ItemSelectIndex_CreateDiscard(u64& work, s32 type, const as::string& addItem);

HIDDEN as::string ItemSelectIndex_Select(u64& work, s32& dex);

static as::string ItemSelect_Select(s32& dex) {
    u64 work;
    return ItemSelectIndex_Select(work, dex);
}

static void ItemSelectIndex_SetSelectable(u64& work, s32& index, bool selectable, bool sameMode) {
    ui::g_Manager->m_SelectWindow->setSelectable(index, selectable, sameMode);
    as::Context::current()->done();
}

static void ItemSelectIndex_SetCheck(u64& work, s32& index, s32 number) {
    s32 i = index;
    ui::hud::SelectWindow* window = ui::g_Manager->m_SelectWindow;
    if (number >= 1) {
        window->m_Work->items[i].flags |= ui::hud::ITEM_CHECKED;
        if (number == 1) {
            window->m_Work->items[i].flags &= ~ui::hud::ITEM_CHECKED_MANY;
        } else {
            window->m_Work->items[i].flags |= ui::hud::ITEM_CHECKED_MANY;
        }
    } else {
        window->m_Work->items[i].flags &= ~ui::hud::ITEM_CHECKED;
        window->m_Work->items[i].flags &= ~ui::hud::ITEM_CHECKED_MANY;
    }
    as::Context::current()->done();
}

static bool ItemSelectIndex_IsCheck(u64& work, s32& index) {
    as::Context::current()->done();
    return (ui::g_Manager->m_SelectWindow->m_Work->items[index].flags & ui::hud::ITEM_CHECKED) != 0;
}

HIDDEN void ItemSelectIndex_Erase(u64& work, s32 dex);

static void ItemSelect_Erase(s32 dex) {
    u64 work;
    ItemSelectIndex_Erase(work, dex);
}

static s32 ItemSelectIndex_GetPrice() {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Price;
}

static void ItemSelectIndex_Close(u64& work) {
    if (as::Context::running()->isFirstCall()) {
        ui::g_Manager->m_SelectWindow->m_Work->closeRequests++;
    }
    bool closed = ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_CLOSED;
    as::Context* context = as::Context::current();
    if (closed) {
        context->done();
    } else {
        context->wait();
    }
}

static void ItemSelect_Close() {
    if (as::Context::running()->isFirstCall()) {
        ui::g_Manager->m_SelectWindow->m_Work->closeRequests++;
    }
    bool closed = ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_CLOSED;
    as::Context* context = as::Context::current();
    if (closed) {
        context->done();
    } else {
        context->wait();
    }
}

static bool ItemSelectIndex_IsPressY() {
    as::Context::current()->done();
    return (ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_PRESS_Y) != 0;
}

static s32 ItemSelectIndex_GetPouchIndex(s32 index) {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Work->items[index].pouchIndex;
}

HIDDEN as::string OtherSelectIndex(s32 type, bool restoreCursor);

HIDDEN s32 SelectIndex(s32 type, bool restoreCursor);

HIDDEN void SelectIndex_Create(s32 type, bool restoreCursor);

HIDDEN s32 SelectIndex_Select();

HIDDEN as::string SelectIndex_SelectLabel();

HIDDEN void SelectIndex_Close();

HIDDEN void TeresaBadgeItemListInit();

HIDDEN as::Variable CoinOn();

HIDDEN void CoinOff(as::Variable& work);

HIDDEN void CoinWait(as::Variable& work);

HIDDEN as::Variable ShineOn();

// The shine and star piece counters share the coin counter's natives.
static void ShineOff(as::Variable& work) { CoinOff(work); }

HIDDEN void ShineWait(as::Variable& work);

HIDDEN as::Variable StarPieceOn();

static void StarPieceOff(as::Variable& work) { CoinOff(work); }

HIDDEN void StarPieceWait(as::Variable& work);

static void GetPartyRank(s32 id, s32& rank) {
    rank = g_PouchData->party[id].lv;
    as::Context::current()->done();
}

static void SetPartyRank(s32 id, s32 rank) {
    g_PouchData->party[id].lv = rank;
    g_PouchData->revisePartyParam();
    pouch::PouchParty& party = g_PouchData->party[id];
    party.hp = party.maxHp;
    as::Context::current()->done();
}

static void SetMarioLevel(s32 hp, s32 fp, s32 bp, bool& badgeClear) {
    ui::hud::SetMarioLevel(hp, fp, bp, &badgeClear);
    as::Context::current()->done();
}

// The script API.
static as::RegisterGlobalProperty s_WINMGR_SELECT_KEYITEM("window", "const as_s32 WINMGR_SELECT_KEYITEM", &ui::hud::WINMGR_SELECT_KEYITEM);
static as::RegisterGlobalProperty s_WINMGR_SELECT_ITEM("window", "const as_s32 WINMGR_SELECT_ITEM", &ui::hud::WINMGR_SELECT_ITEM);
static as::RegisterGlobalProperty s_WINMGR_SELECT_ITEM_DISCARD("window", "const as_s32 WINMGR_SELECT_ITEM_DISCARD", &ui::hud::WINMGR_SELECT_ITEM_DISCARD);
static as::RegisterGlobalProperty s_WINMGR_SELECT_BADGE("window", "const as_s32 WINMGR_SELECT_BADGE", &ui::hud::WINMGR_SELECT_BADGE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_SHOP_SELL("window", "const as_s32 WINMGR_SELECT_SHOP_SELL", &ui::hud::WINMGR_SELECT_SHOP_SELL);
static as::RegisterGlobalProperty s_WINMGR_SELECT_SHOP_LEAVE("window", "const as_s32 WINMGR_SELECT_SHOP_LEAVE", &ui::hud::WINMGR_SELECT_SHOP_LEAVE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_SHOP_RECEIVE("window", "const as_s32 WINMGR_SELECT_SHOP_RECEIVE", &ui::hud::WINMGR_SELECT_SHOP_RECEIVE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_PARTYSELECT("window", "const as_s32 WINMGR_SELECT_MODE_PARTYSELECT", &ui::hud::WINMGR_SELECT_MODE_PARTYSELECT);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_PARTYUP("window", "const as_s32 WINMGR_SELECT_MODE_PARTYUP", &ui::hud::WINMGR_SELECT_MODE_PARTYUP);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_PARTYDOWN("window", "const as_s32 WINMGR_SELECT_MODE_PARTYDOWN", &ui::hud::WINMGR_SELECT_MODE_PARTYDOWN);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_MARIOLEVELUP("window", "const as_s32 WINMGR_SELECT_MODE_MARIOLEVELUP", &ui::hud::WINMGR_SELECT_MODE_MARIOLEVELUP);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_MARIOLEVELDOWN("window", "const as_s32 WINMGR_SELECT_MODE_MARIOLEVELDOWN", &ui::hud::WINMGR_SELECT_MODE_MARIOLEVELDOWN);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BADGEBUY("window", "const as_s32 WINMGR_SELECT_MODE_BADGEBUY", &ui::hud::WINMGR_SELECT_MODE_BADGEBUY);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BADGESELL("window", "const as_s32 WINMGR_SELECT_MODE_BADGESELL", &ui::hud::WINMGR_SELECT_MODE_BADGESELL);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BADGECHANGE("window", "const as_s32 WINMGR_SELECT_MODE_BADGECHANGE", &ui::hud::WINMGR_SELECT_MODE_BADGECHANGE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BOTTAKURUCHANGE("window", "const as_s32 WINMGR_SELECT_MODE_BOTTAKURUCHANGE", &ui::hud::WINMGR_SELECT_MODE_BOTTAKURUCHANGE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BOTTAKURU100("window", "const as_s32 WINMGR_SELECT_MODE_BOTTAKURU100", &ui::hud::WINMGR_SELECT_MODE_BOTTAKURU100);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BOTTAKURU_WIN("window", "const as_s32 WINMGR_SELECT_MODE_BOTTAKURU_WIN", &ui::hud::WINMGR_SELECT_MODE_BOTTAKURU_WIN);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BOTTAKURU_DOU("window", "const as_s32 WINMGR_SELECT_MODE_BOTTAKURU_DOU", &ui::hud::WINMGR_SELECT_MODE_BOTTAKURU_DOU);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_BTERESACHANGE("window", "const as_s32 WINMGR_SELECT_MODE_BTERESACHANGE", &ui::hud::WINMGR_SELECT_MODE_BTERESACHANGE);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_JOHOYAPERFECT("window", "const as_s32 WINMGR_SELECT_MODE_JOHOYAPERFECT", &ui::hud::WINMGR_SELECT_MODE_JOHOYAPERFECT);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_LUIGI("window", "const as_s32 WINMGR_SELECT_MODE_LUIGI", &ui::hud::WINMGR_SELECT_MODE_LUIGI);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_SEVENWONDERS("window", "const as_s32 WINMGR_SELECT_MODE_SEVENWONDERS", &ui::hud::WINMGR_SELECT_MODE_SEVENWONDERS);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_MOKORIM("window", "const as_s32 WINMGR_SELECT_MODE_MOKORIM", &ui::hud::WINMGR_SELECT_MODE_MOKORIM);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_JOHOYAKETI("window", "const as_s32 WINMGR_SELECT_MODE_JOHOYAKETI", &ui::hud::WINMGR_SELECT_MODE_JOHOYAKETI);
static as::RegisterGlobalProperty s_WINMGR_SELECT_ITEM_COOK("window", "const as_s32 WINMGR_SELECT_ITEM_COOK", &ui::hud::WINMGR_SELECT_ITEM_COOK);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_QUEST("window", "const as_s32 WINMGR_SELECT_MODE_QUEST", &ui::hud::WINMGR_SELECT_MODE_QUEST);
static as::RegisterGlobalProperty s_WINMGR_SELECT_MODE_ACMASTER("window", "const as_s32 WINMGR_SELECT_MODE_ACMASTER", &ui::hud::WINMGR_SELECT_MODE_ACMASTER);
static as::RegisterGlobalProperty s_WINMGR_SELECT_BADGE_DISCARD("window", "const as_s32 WINMGR_SELECT_BADGE_DISCARD", &ui::hud::WINMGR_SELECT_BADGE_DISCARD);
static as::RegisterGlobalFunction s_ItemSelect("window", asFUNCTION(ItemSelect), "string ItemSelect(array<string>& array)");
static as::RegisterGlobalFunction s_ItemSelect_Create("window", asFUNCTION(ItemSelect_Create), "void ItemSelect_Create(array<string>& array)");
static as::RegisterGlobalFunction s_SelectWindowSetArg("window", asFUNCTION(SelectWindowSetArg), "void SelectWindowSetArg(int arg0)");
static as::RegisterGlobalFunction s_SelectWindowSetArgTitle("window", asFUNCTION(SelectWindowSetArgTitle), "void SelectWindowSetArgTitle(const ::string& title)");
static as::RegisterGlobalFunction s_SelectWindowChangeType("window", asFUNCTION(SelectWindowChangeType), "void SelectWindowChangeType(int type)");
static as::RegisterGlobalFunction s_SelectWindowGetCursor("window", asFUNCTION(SelectWindowGetCursor), "int SelectWindowGetCursor()");
static as::RegisterGlobalFunction s_ItemSelectIndex_Create("window", asFUNCTION(ItemSelectIndex_Create), "void ItemSelectIndex_Create(as_u64& work, int type)");
static as::RegisterGlobalFunction s_ItemSelectIndex_CreateDiscard("window", asFUNCTION(ItemSelectIndex_CreateDiscard), "void ItemSelectIndex_CreateDiscard(as_u64& work, int type, const ::string& addItem)");
static as::RegisterGlobalFunction s_ItemSelectIndex_Select("window", asFUNCTION(ItemSelectIndex_Select), "string ItemSelectIndex_Select(as_u64& work, as_s32& index)");
static as::RegisterGlobalFunction s_ItemSelect_Select("window", asFUNCTION(ItemSelect_Select), "string ItemSelect_Select(as_s32& index)");
static as::RegisterGlobalFunction s_ItemSelectIndex_SetSelectable("window", asFUNCTION(ItemSelectIndex_SetSelectable), "void ItemSelectIndex_SetSelectable(as_u64& work, as_s32& index, bool selectable, bool sameMode=false)");
static as::RegisterGlobalFunction s_ItemSelectIndex_SetCheck("window", asFUNCTION(ItemSelectIndex_SetCheck), "void ItemSelectIndex_SetCheck(as_u64& work, as_s32& index, int number)");
static as::RegisterGlobalFunction s_ItemSelectIndex_IsCheck("window", asFUNCTION(ItemSelectIndex_IsCheck), "bool ItemSelectIndex_IsCheck(as_u64& work, as_s32& index)");
static as::RegisterGlobalFunction s_ItemSelectIndex_Erase("window", asFUNCTION(ItemSelectIndex_Erase), "void ItemSelectIndex_Erase(as_u64& work, as_s32 index)");
static as::RegisterGlobalFunction s_ItemSelect_Erase("window", asFUNCTION(ItemSelect_Erase), "void ItemSelect_Erase(as_s32 index)");
static as::RegisterGlobalFunction s_ItemSelectIndex_GetPrice("window", asFUNCTION(ItemSelectIndex_GetPrice), "int ItemSelectIndex_GetPrice()");
static as::RegisterGlobalFunction s_ItemSelectIndex_Close("window", asFUNCTION(ItemSelectIndex_Close), "void ItemSelectIndex_Close(as_u64& work)");
static as::RegisterGlobalFunction s_ItemSelect_Close("window", asFUNCTION(ItemSelect_Close), "void ItemSelect_Close()");
static as::RegisterGlobalFunction s_ItemSelectIndex_IsPressY("window", asFUNCTION(ItemSelectIndex_IsPressY), "bool ItemSelectIndex_IsPressY()");
static as::RegisterGlobalFunction s_ItemSelectIndex_GetPouchIndex("window", asFUNCTION(ItemSelectIndex_GetPouchIndex), "int ItemSelectIndex_GetPouchIndex(int index)");
static as::RegisterGlobalFunction s_OtherSelectIndex("window", asFUNCTION(OtherSelectIndex), "string OtherSelectIndex(int type, bool restoreCursor=false)");
static as::RegisterGlobalFunction s_SelectIndex("window", asFUNCTION(SelectIndex), "int SelectIndex(int type, bool restoreCursor=false)");
static as::RegisterGlobalFunction s_SelectIndex_Create("window", asFUNCTION(SelectIndex_Create), "void SelectIndex_Create(int type, bool restoreCursor=false)");
static as::RegisterGlobalFunction s_SelectIndex_Select("window", asFUNCTION(SelectIndex_Select), "int SelectIndex_Select()");
static as::RegisterGlobalFunction s_SelectIndex_SelectLabel("window", asFUNCTION(SelectIndex_SelectLabel), "string SelectIndex_SelectLabel()");
static as::RegisterGlobalFunction s_SelectIndex_Close("window", asFUNCTION(SelectIndex_Close), "void SelectIndex_Close()");
static as::RegisterGlobalFunction s_TeresaBadgeItemListInit("window", asFUNCTION(TeresaBadgeItemListInit), "void TeresaBadgeItemListInit()");
static as::RegisterGlobalFunction s_CoinOn("window", asFUNCTION(CoinOn), "as::Variable CoinOn()");
static as::RegisterGlobalFunction s_CoinOff("window", asFUNCTION(CoinOff), "void CoinOff(as::Variable& work)");
static as::RegisterGlobalFunction s_CoinWait("window", asFUNCTION(CoinWait), "void CoinWait(as::Variable& work)");
static as::RegisterGlobalFunction s_ShineOn("window", asFUNCTION(ShineOn), "as::Variable ShineOn()");
static as::RegisterGlobalFunction s_ShineOff("window", asFUNCTION(ShineOff), "void ShineOff(as::Variable& work)");
static as::RegisterGlobalFunction s_ShineWait("window", asFUNCTION(ShineWait), "void ShineWait(as::Variable& work)");
static as::RegisterGlobalFunction s_StarPieceOn("window", asFUNCTION(StarPieceOn), "as::Variable StarPieceOn()");
static as::RegisterGlobalFunction s_StarPieceOff("window", asFUNCTION(StarPieceOff), "void StarPieceOff(as::Variable& work)");
static as::RegisterGlobalFunction s_StarPieceWait("window", asFUNCTION(StarPieceWait), "void StarPieceWait(as::Variable& work)");
static as::RegisterGlobalFunction s_GetPartyRank("window", asFUNCTION(GetPartyRank), "void GetPartyRank(as_s32 party_id, as_s32& rank)");
static as::RegisterGlobalFunction s_SetPartyRank("window", asFUNCTION(SetPartyRank), "void SetPartyRank(as_s32 party_id, as_s32 rank)");
static as::RegisterGlobalFunction s_SetMarioLevel("window", asFUNCTION(SetMarioLevel), "void SetMarioLevel(as_s32 hp, as_s32 fp, as_s32 bp, bool& badge_clear)");
