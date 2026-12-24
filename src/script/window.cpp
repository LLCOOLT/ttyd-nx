// The script namespace `window`: the select window (ui::hud::SelectWindow) and the HUD counters.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "pouch/pouch.h"
#include "wld/btl/constants.h"
#include "script/badgeshop.h"
#include "script/game.h"
#include "ui/hud/select_window.h"
#include "ui/hud/selector.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

using pouch::g_PouchData;

/** The index of the item called `name` in the item table, or -1. */
static size_t GetItemIndex(const char* name) {
    typedef snd::fnd::StringFind<const wld::fld::item::ItemData> Table;
    const Table& table = wld::fld::data::g_ItemFind;
    if (table.m_Sorted == nullptr) {
        return static_cast<u32>(-1);
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return static_cast<u32>(-1);
    }
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

static void SetKindValue(ui::hud::SelectValue& kind, s32 type);

/** Gives the select window the kind `type` and makes it build itself again. */
static void ChangeKind(ui::hud::SelectWindow* window, s32 type) {
    window->m_WindowLayer.finalize();
    SetKindValue(window->m_Work->kind, type);
    window->buildWindow(type);
    window->m_Prepared = false;
    window->m_BuildStep = ui::hud::SELECT_BUILD_LOAD;
}

/** The items ItemSelect offers (indices into the item table, -1 after the last). */
static s32 s_ItemSelectItems[64];
/** The items ItemSelect_Create offers, in the same form. */
static s32 s_ItemSelectCreateItems[64];

/** The name of item `index` of the item table. */
static const char* ItemName(s32 index) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    const wld::fld::item::ItemData* data = table != nullptr ? &table[index] : nullptr;
    return data->id;
}

/** Sets the select window's kind to the value a native passes: wld::btl::Same stands for none. */
static void SetKindValue(ui::hud::SelectValue& kind, s32 type) {
    bool same = type == wld::btl::Same;
    s32 tag = same ? wld::btl::Same : ui::hud::SELECT_VALUE_INT;
    s64 value = same ? 0 : type;
    kind.type = tag;
    kind.value.i = value;
}

/** The pouch's value a HUD counter runs towards. The game leaves it unset for another kind. */
static s32 CounterTarget(const ui::hud::CounterWork* counter) {
    s32 target;
    switch (counter->kind) {
    case ui::hud::COUNTER_COIN:
        target = g_PouchData->coin;
        break;
    case ui::hud::COUNTER_SHINE:
        target = g_PouchData->superCoin;
        break;
    case ui::hud::COUNTER_STAR_PIECE:
        target = g_PouchData->starPiece;
        break;
    }
    return target;
}

/** The pouch's value a HUD counter runs towards, 0 for a counter of another kind (CoinOff). */
static s32 CounterTargetOrZero(const ui::hud::CounterWork* counter) {
    switch (counter->kind) {
    case ui::hud::COUNTER_COIN:
        return g_PouchData->coin;
    case ui::hud::COUNTER_SHINE:
        return g_PouchData->superCoin;
    case ui::hud::COUNTER_STAR_PIECE:
        return g_PouchData->starPiece;
    default:
        return 0;
    }
}

/** Opens the HUD counter of `kind`; the script keeps its work. */
static as::Variable CounterOn(s32 kind) {
    ui::hud::CounterWork* counter;
    ui::hud::OpenCounter(kind, &counter);
    as::Context::current()->done();
    return as::Variable(static_cast<void*>(counter));
}

/** Waits until the counter shows the pouch's value. */
static void CounterWait(as::Variable& work) {
    ui::hud::CounterWork* counter = static_cast<ui::hud::CounterWork*>(work.getPointer());
    bool busy = false;
    if (counter != nullptr) {
        s32 target = CounterTarget(counter);
        busy = counter->value != target;
    }
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
        return;
    }
    context->done();
}

/** Lets the player choose one of the items `array` (at most 62) and gives its id, "" for none. */
static as::string ItemSelect(CScriptArray* array) {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    if (as::Context::running()->isFirstCall()) {
        work = nullptr;
        if (array->GetSize() > 62) {
            as::Context::current()->done();
            return "";
        }
        for (s32 i = 0; i < 64; i++) {
            s_ItemSelectItems[i] = -1;
        }
        for (u32 i = 0; i < array->GetSize(); i++) {
            as::string name = *static_cast<as::string*>(array->At(i));
            s_ItemSelectItems[i] = GetItemIndex(name.c_str());
        }
        ChangeKind(ui::g_Manager->m_SelectWindow, ui::hud::WINMGR_SELECT_KEYITEM);
    }
    if (!ui::g_Manager->m_SelectWindow->prepare()) {
        as::Context::current()->wait();
        return "";
    }
    void* opened = work;
    s32 item;
    s32 cursor;
    s32 decided = ui::hud::RunItemSelectWindow(opened == nullptr, &work, s_ItemSelectItems, &item, &cursor, "");
    if (opened == nullptr) {
        as::Context* ctx = as::Context::current();
        std::function<void()> onAbort = [work] { ui::g_Manager->m_SelectWindow->m_Work->step++; };
        ctx->m_AbortHandler = onAbort;
    }
    as::Context* context = as::Context::current();
    if (!decided) {
        context->wait();
        return "";
    }
    context->done();
    if (item >= 0) {
        return ItemName(item);
    }
    return "";
}

/** The index of the item called `name` in the item table, or -1 (as a u32) when it is not found. */
static size_t FindItemIndex(const char* name) {
    typedef snd::fnd::StringFind<const wld::fld::item::ItemData> Table;
    const Table& table = wld::fld::data::g_ItemFind;
    if (table.m_Sorted == nullptr) {
        return static_cast<u32>(-1);
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return static_cast<u32>(-1);
    }
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

/** Opens the item select window over the items of `array`; ItemSelect_Select runs it. */
static void ItemSelect_Create(CScriptArray& array) {
    if (as::Context::running()->isFirstCall()) {
        if (array.GetSize() > 62) {
            as::Context::current()->done();
            return;
        }
        for (s32 i = 0; i < 64; i++) {
            s_ItemSelectCreateItems[i] = -1;
        }
        for (u32 i = 0; i < array.GetSize(); i++) {
            as::string name = *static_cast<as::string*>(array.At(i));
            s_ItemSelectCreateItems[i] = FindItemIndex(name.c_str());
        }
        ChangeKind(ui::g_Manager->m_SelectWindow, ui::hud::WINMGR_SELECT_KEYITEM);
    }
    if (!ui::g_Manager->m_SelectWindow->prepare()) {
        as::Context::current()->wait();
        return;
    }
    ui::hud::OpenItemSelectWindow(s_ItemSelectCreateItems, std::string(""));
    as::Context::current()->done();
}

/** Sets the number the selection window works with (SelectWindow::m_Arg). */
static void SelectWindowSetArg(s32 arg) {
    ui::g_Manager->m_SelectWindow->m_Arg = arg;
    as::Context::current()->done();
}

/** Sets the text the selection window's title takes in. */
static void SelectWindowSetArgTitle(const as::string& title) {
    ui::hud::SelectWindow* window = ui::g_Manager->m_SelectWindow;
    window->setArgTitle(title.c_str());
    as::Context::current()->done();
}

/** Changes the open selection window to kind `type` and waits until it is ready. */
static void SelectWindowChangeType(s32 type) {
    if (as::Context::running()->isFirstCall()) {
        ChangeKind(ui::g_Manager->m_SelectWindow, type);
    }
    bool ready = ui::g_Manager->m_SelectWindow->prepare();
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return;
    }
    context->done();
}

/** The row the cursor of the selection window is on. */
static s32 SelectWindowGetCursor() {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Work->cursor;
}

/** Opens the item select window of kind `type`; the script keeps its work. */
static void ItemSelectIndex_Create(u64& work, s32 type) {
    if (as::Context::running()->isFirstCall()) {
        ChangeKind(ui::g_Manager->m_SelectWindow, type);
    }
    if (!ui::g_Manager->m_SelectWindow->prepare()) {
        as::Context::current()->wait();
        return;
    }
    void* opened;
    ui::hud::OpenItemSelectIndexWindow(&opened, type, std::string(""));
    work = reinterpret_cast<u64>(opened);
    as::Context::current()->done();
}

/**
 * Opens the item select window of kind `type` with `addItem` listed first: the item to take in place of the one
 * that is thrown away. The script keeps the work of the window.
 */
static void ItemSelectIndex_CreateDiscard(u64& work, s32 type, const as::string& addItem) {
    if (as::Context::running()->isFirstCall()) {
        ChangeKind(ui::g_Manager->m_SelectWindow, type);
    }
    if (!ui::g_Manager->m_SelectWindow->prepare()) {
        as::Context::current()->wait();
        return;
    }
    void* opened;
    ui::hud::OpenItemSelectIndexWindow(&opened, type, std::string(addItem.c_str()));
    work = reinterpret_cast<u64>(opened);
    as::Context::current()->done();
}

/** Waits for a choice in the open item window; gives the item's id and its row in `dex`. */
static as::string ItemSelectIndex_Select(u64& work, s32& dex) {
    if (as::Context::running()->isFirstCall()) {
        as::Context* ctx = as::Context::current();
        std::function<void()> onAbort = [] { ui::g_Manager->m_SelectWindow->close(); };
        ctx->m_AbortHandler = onAbort;
    }
    if (as::Context::running()->isFirstCall()) {
        ui::hud::SelectWork* selectWork = ui::g_Manager->m_SelectWindow->m_Work;
        selectWork->flags &=
            ~(ui::hud::WORK_DECIDED | ui::hud::WORK_CANCELLED | ui::hud::WORK_CLOSED | ui::hud::WORK_PRESS_Y);
        if (selectWork->step > ui::hud::SELECT_STEP_SHOW_CURSOR) {
            selectWork->step = ui::hud::SELECT_STEP_SHOW_CURSOR;
        }
    }
    ui::hud::SelectWork* selectWork = ui::g_Manager->m_SelectWindow->m_Work;
    u16 flags = selectWork->flags;
    s32 item = 0;
    bool waiting = true;
    if (flags & ui::hud::WORK_DECIDED) {
        s32 cursor;
        if (flags & ui::hud::WORK_CANCELLED) {
            cursor = selectWork->cursor;
            item = -1;
        } else {
            item = selectWork->addItem;
            cursor = selectWork->cursor;
            if (item == 0 || cursor != 0 || !(flags & ui::hud::WORK_CAN_CANCEL)) {
                item = static_cast<u16>(selectWork->items[cursor].itemId);
            } else {
                cursor = 0;
            }
        }
        if (item != 0) {
            waiting = false;
            dex = cursor;
        }
    }
    as::Context* ctx = as::Context::current();
    if (waiting) {
        ctx->wait();
    } else {
        ctx->done();
        if (item >= 0) {
            return ItemName(item);
        }
    }
    return "";
}

/** Waits for a choice in the window ItemSelect_Create opened; gives the item's id and its row in `dex`. */
static as::string ItemSelect_Select(s32& dex) {
    u64 work;
    return ItemSelectIndex_Select(work, dex);
}

/** Sets whether row `index` can be chosen. */
static void ItemSelectIndex_SetSelectable(u64& work, s32& index, bool selectable, bool sameMode) {
    ui::g_Manager->m_SelectWindow->setSelectable(index, selectable, sameMode);
    as::Context::current()->done();
}

/** Puts a check mark or a number on row `index`; a `number` below 1 takes it off. */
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

/** Whether row `index` has a check mark. */
static bool ItemSelectIndex_IsCheck(u64& work, s32& index) {
    as::Context::current()->done();
    return (ui::g_Manager->m_SelectWindow->m_Work->items[index].flags & ui::hud::ITEM_CHECKED) != 0;
}

/** Takes row `dex` out of the item window and waits until it is gone. */
static void ItemSelectIndex_Erase(u64& work, s32 dex) {
    if (as::Context::running()->isFirstCall()) {
        as::Context* ctx = as::Context::current();
        std::function<void()> onAbort = [] { ui::g_Manager->m_SelectWindow->close(); };
        ctx->m_AbortHandler = onAbort;
    }
    if (as::Context::running()->isFirstCall()) {
        ui::hud::SelectWindow* window = ui::g_Manager->m_SelectWindow;
        window->m_EraseIndex = dex;
        window->m_EraseRequest = ui::hud::SELECT_ERASE_START;
    }
    s32 request = ui::g_Manager->m_SelectWindow->m_EraseRequest;
    as::Context* context = as::Context::current();
    if (request != ui::hud::SELECT_ERASE_NONE) {
        context->wait();
        return;
    }
    context->done();
}

/** Takes row `dex` out of the window ItemSelect_Create opened and waits until it is gone. */
static void ItemSelect_Erase(s32 dex) {
    u64 work;
    ItemSelectIndex_Erase(work, dex);
}

/** The price shown in the item window. */
static s32 ItemSelectIndex_GetPrice() {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Price;
}

/** Closes the item window and waits until it is gone. */
static void ItemSelectIndex_Close(u64& work) {
    if (as::Context::running()->isFirstCall()) {
        ui::g_Manager->m_SelectWindow->m_Work->step++;
    }
    bool closed = ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_CLOSED;
    as::Context* context = as::Context::current();
    if (!closed) {
        context->wait();
        return;
    }
    context->done();
}

/** Closes the window ItemSelect_Create opened and waits until it is gone. */
static void ItemSelect_Close() {
    if (as::Context::running()->isFirstCall()) {
        ui::g_Manager->m_SelectWindow->m_Work->step++;
    }
    bool closed = ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_CLOSED;
    as::Context* context = as::Context::current();
    if (!closed) {
        context->wait();
        return;
    }
    context->done();
}

/** Whether the player pressed Y in the item window. */
static bool ItemSelectIndex_IsPressY() {
    as::Context::current()->done();
    return (ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_PRESS_Y) != 0;
}

/** Where in the pouch the item of row `index` is. */
static s32 ItemSelectIndex_GetPouchIndex(s32 index) {
    as::Context::current()->done();
    return ui::g_Manager->m_SelectWindow->m_Work->items[index].pouchIndex;
}

/** Runs the select window of kind `type` and gives the label of the row chosen, "" on cancel. */
static as::string OtherSelectIndex(s32 type, bool restoreCursor) {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    s32 index;
    std::string label;
    s32 decided =
        ui::hud::RunSelectWindow(as::Context::running()->isFirstCall(), &work, type, &index, &label, restoreCursor);
    as::Context* context = as::Context::current();
    if (!decided) {
        context->wait();
        return "";
    }
    context->done();
    if (index >= 0) {
        return label.c_str();
    }
    return "";
}

/** Runs the select window of kind `type` and gives the row chosen (0 until then). */
static s32 SelectIndex(s32 type, bool restoreCursor) {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    s32 index;
    std::string label;
    s32 decided =
        ui::hud::RunSelectWindow(as::Context::running()->isFirstCall(), &work, type, &index, &label, restoreCursor);
    as::Context* context = as::Context::current();
    if (!decided) {
        context->wait();
        return 0;
    }
    context->done();
    return index;
}

/** Opens the selection window of kind `type`. */
static void SelectIndex_Create(s32 type, bool restoreCursor) {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    work = ui::hud::OpenSelectIndexWindow(type, restoreCursor);
    as::Context::current()->done();
}

/** Runs the window SelectIndex_Create opened and gives the row chosen (0 until then). */
static s32 SelectIndex_Select() {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    std::string label;
    s32 index;
    s32 decided = ui::hud::RunOpenedSelectWindow(as::Context::running()->isFirstCall(), &work, &index, &label);
    as::Context* context = as::Context::current();
    if (!decided) {
        context->wait();
        return 0;
    }
    context->done();
    return index;
}

/** Runs the window SelectIndex_Create opened and gives the label of the row chosen, "" until then. */
static as::string SelectIndex_SelectLabel() {
    void*& work = as::Context::current()->m_NativeWork.refPointer();
    std::string label;
    s32 index;
    s32 decided = ui::hud::RunOpenedSelectWindow(as::Context::running()->isFirstCall(), &work, &index, &label);
    as::Context* context = as::Context::current();
    if (!decided) {
        context->wait();
        return "";
    }
    context->done();
    return label.c_str();
}

/** Closes the selection window and waits until it is gone. */
static void SelectIndex_Close() {
    as::Context::current()->m_NativeWork.refPointer();
    if (as::Context::running()->isFirstCall()) {
        ui::g_Manager->m_SelectWindow->m_Work->step++;
    }
    bool closed = ui::g_Manager->m_SelectWindow->m_Work->flags & ui::hud::WORK_CLOSED;
    as::Context* context = as::Context::current();
    if (!closed) {
        context->wait();
        return;
    }
    context->done();
}

/** Makes the item list of the bunny Boo who gives badges for casino cards. */
static void TeresaBadgeItemListInit() {
    badgeshop::TeresaBadgeItemListInit();
    as::Context::current()->done();
}

/** Opens the coin counter; the script keeps its work. */
static as::Variable CoinOn() {
    return CounterOn(ui::hud::COUNTER_COIN);
}

/** Closes the counter once it shows the pouch's value; the shine sprite and star piece natives use it too. */
static void CoinOff(as::Variable& work) {
    ui::hud::CounterWork* counter = static_cast<ui::hud::CounterWork*>(work.getPointer());
    if (counter != nullptr) {
        s32 target = CounterTargetOrZero(counter);
        if (counter->value != target) {
            as::Context::running()->wait();
            return;
        }
        s32 index = counter->entry;
        if (ui::hud::g_CounterEntries[index].flags & ui::hud::COUNTER_ENTRY_ACTIVE) {
            ui::hud::CounterEntry& entry = ui::hud::g_CounterEntries[index];
            entry.state = ui::hud::COUNTER_STATE_CLOSE;
            entry.timer = 0;
            entry.flags |= ui::hud::COUNTER_ENTRY_CLOSING;
        }
    }
    work.setPointer(nullptr);
    as::Context::current()->done();
}

/** Waits until the coin counter shows the pouch's coins. */
static void CoinWait(as::Variable& work) {
    CounterWait(work);
}

/** Opens the counter of the shine sprites; the script keeps its work. */
static as::Variable ShineOn() {
    return CounterOn(ui::hud::COUNTER_SHINE);
}

/** Closes the counter of the shine sprites once it shows the pouch's number. */
static void ShineOff(as::Variable& work) {
    CoinOff(work);
}

/** Waits until the counter shows the pouch's shine sprites. */
static void ShineWait(as::Variable& work) {
    CounterWait(work);
}

/** Opens the counter of the star pieces; the script keeps its work. */
static as::Variable StarPieceOn() {
    return CounterOn(ui::hud::COUNTER_STAR_PIECE);
}

/** Closes the counter of the star pieces once it shows the pouch's number. */
static void StarPieceOff(as::Variable& work) {
    CoinOff(work);
}

/** Waits until the counter shows the pouch's star pieces. */
static void StarPieceWait(as::Variable& work) {
    CounterWait(work);
}

/** The rank of partner `id`. */
static void GetPartyRank(s32 id, s32& rank) {
    rank = g_PouchData->party[id].lv;
    as::Context::current()->done();
}

/** Sets the rank of partner `id` and fills the partner's HP. */
static void SetPartyRank(s32 id, s32 rank) {
    g_PouchData->party[id].lv = rank;
    g_PouchData->revisePartyParam();
    pouch::PouchParty& party = g_PouchData->party[id];
    party.hp = party.maxHp;
    as::Context::current()->done();
}

/** Sets Mario's HP, FP and BP by level; `badgeClear` tells whether his badges were taken off. */
static void SetMarioLevel(s32 hp, s32 fp, s32 bp, bool& badgeClear) {
    ui::hud::SetMarioLevel(hp, fp, bp, &badgeClear);
    as::Context::current()->done();
}

/** The constants and natives of the script namespace `window`. */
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
