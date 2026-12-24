// The windows that ask the player something: the msg::pm2 select core, the message windows, the select window's
// list, the coin counter windows, and the HUD's selector with its buttons (ui::hud::Selector).

#include "ui/hud/selector.h"
#include "fake.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "dbg/draw_manager.h"
#include "msg/manager.h"
#include "font/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "msg/tag.h"
#include "msg/text_writer.h"
#include "nn/font/font_TextWriterBase.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "ui/hud/items.h"
#include "ui/hud/message_window.h"
#include "ui/manager.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "gfx/shapes/text_pane.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/chr/chr.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include <cstdio>
#include "script/game.h"
#include "script/johoya.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_root.h"
#include "ui/hud/select_window.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "script/field.h"
#include "script/gor_Irai.h"
#include "sys/qqsort.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/res/res.h"
#include "wld/system.h"

using pouch::g_PouchData;

namespace ui {
namespace hud {


// ---- The msg::pm2 select core, the select window's helpers and the counter windows. The names follow the
// GameCube version's winmgr and evt_window.

namespace {

/** The select window's work. */
inline SelectWork* GetSelectWork() {
    return g_Manager->m_SelectWindow->m_Work;
}

/**
 * The index of the item called `name` in the item table, 0 for an empty name, -1 when the table does not have
 * it (wld::fld::data::GetItemIndex, inlined).
 */
inline s32 FindSelectItem(const std::string& name) {
    if (name.empty()) {
        return 0;
    }
    const char* key = name.c_str();
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    if (table != nullptr && table[0].id != nullptr) {
        s32 i = 0;
        while (table[i].id != nullptr) {
            if (strcmp(table[i].id, key) == 0) {
                return i;
            }
            i++;
        }
    }
    return -1;
}

}  // namespace

/**
 * The counter windows' state (g_CounterReady tells whether g_CounterEntries is set up), the counter the window
 * natives open, and the frames before the next coin sound (GC coinwin_se_wait).
 */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) bool g_CounterReady;
extern __attribute__((visibility("hidden"))) CounterWork g_CounterWork;
extern __attribute__((visibility("hidden"))) s32 g_CounterSEWait;
/** What a counter window is. */
extern __attribute__((visibility("hidden"))) const CounterDesc s_CounterDesc;

}  // namespace hud
}  // namespace ui

/** The help text, as UTF-8. */
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];

namespace msg {
namespace pm2 {

/** The message window whose index `window` points to. */
static inline ui::hud::MessageWindow& WindowOf(s32* window) {
    s32 index = *window;
    return ui::hud::g_MessageWindowManager->m_Windows[index];
}

/** Opens a choice at the first call and then waits: 0 while it is open, 2 once `result` holds the choice. */
// FAKE: noinline: the original calls it as a function and does not use that it only returns 0 or 2.
__attribute__((noinline)) s32 SelectCore(bool first, s32* window, s32* result, s32 reserved,
                                           const char* label, s32 cursor, const WindowParam* param,
                                           const math::Vec3* pos) {
    if (first) {
        u16 text[0x400];
        const char* ownerLabel;
        if ((reserved & 1) == 0) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            // FAKE: an empty asm keeps the two ways to this point apart from what follows.
            FAKE_BARRIER();
            ownerLabel = label;
            label = g_HelpText;
        } else {
            ownerLabel = "DIRECT";
        }
        WindowParam* mutableParam = const_cast<WindowParam*>(param);
        // FAKE: the assignments stand inside the copy's initialiser, so that the copy is made without reading
        // the label again.
        {
            WindowParam copy = (mutableParam->label = ownerLabel, mutableParam->windowType = ui::hud::MessageWindow::TYPE_SELECT,
                                mutableParam->reserved = cursor, *param);
            *window = ui::hud::EntryMessage(label, nullptr, 0x14, &copy);
        }
        ui::hud::MessageWindow& win = WindowOf(window);
        // The position is read once, before the switch.
        math::Vec3 p = *pos;
        switch (win.m_Type) {
        case ui::hud::MessageWindow::TYPE_NORMAL:
        case ui::hud::MessageWindow::TYPE_PLATE:
        case ui::hud::MessageWindow::TYPE_SYSTEM:
        case ui::hud::MessageWindow::TYPE_KANBAN:
        case ui::hud::MessageWindow::TYPE_BOSS:
        case ui::hud::MessageWindow::TYPE_DIARY:
        case ui::hud::MessageWindow::TYPE_TEC:
        case ui::hud::MessageWindow::TYPE_MAJO:
        case ui::hud::MessageWindow::TYPE_HOUSOU: {
            win.m_PosX = p.get_x();
            win.m_PosY = p.get_y();
            break;
        }
        case ui::hud::MessageWindow::TYPE_SELECT: {
            win.m_PosX = p.get_x();
            win.m_PosY = p.get_y();
            ui::hud::Selector* sel = win.m_Selector;
            sel->m_CellPos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
            for (ui::hud::Selector::Cell* cell : sel->m_Cells) {
                cell->m_Pos = math::Vec3(sel->m_CellPos.get_x(), sel->m_CellPos.get_y(), sel->m_CellPos.get_z());
            }
            break;
        }
        }
        (*WindowOf(window).m_Owner)->m_Label = ownerLabel;
    }
    if ((WindowOf(window).m_Flags & ui::hud::MessageWindow::FLAG_BUSY) != 0) {
        return 0;
    }
    // Without an owner the choice is not read, but the open flag is still tested.
    if (WindowOf(window).m_Owner != nullptr && *WindowOf(window).m_Owner != nullptr) {
        *result = WindowOf(window).m_Selector->getChoice();
    }
    if ((WindowOf(window).m_Flags & ui::hud::MessageWindow::FLAG_OPEN) != 0) {
        ui::hud::MessageWindow& win = WindowOf(window);
        if (ui::hud::MessageWindowOwner** slot = win.m_Owner) {
            delete *slot;
            *slot = nullptr;
            ui::hud::WorkBlockOf(slot)->lifetime = wld::WORK_BLOCK_FREE;
        }
        win.m_Flags = 0;
        win.m_Owner = nullptr;
    }
    return 2;
}

}  // namespace pm2
}  // namespace msg

namespace ui {
namespace hud {

/** Opens the window to choose one of the items of the list `items`, with `addItem` as one more. */
// FAKE: noinline: otherwise ItemSelect_Create learns that `addItem` is only read and drops the destructor of the
// string it passes.
__attribute__((noinline)) void OpenItemSelectWindow(const s32* items, std::string addItem) {
    s32 item = FindSelectItem(addItem);
    SelectValue kind;
    kind.type = SELECT_VALUE_LIST;
    kind.value.list = items;
    OpenSelectWindow(kind, item, 1, false, false);
}

/**
 * Opens the window to choose an item, with `addItem` as one more, and stores its work in `*work`. `type` is
 * the number the window opens with, or SELECT_VALUE_NULL for none.
 */
// FAKE: noinline: the original calls it as a function from ItemSelectIndex_Create and its discard version.
__attribute__((noinline)) void OpenItemSelectIndexWindow(void** work, s32 type, std::string addItem) {
    s32 item = FindSelectItem(addItem);
    SelectValue kind;
    if (type == SELECT_VALUE_NULL) {
        kind.type = SELECT_VALUE_NULL;
        kind.value.i = 0;
        *work = OpenSelectWindow(kind, item, 1, false, false);
    } else {
        kind.type = SELECT_VALUE_INT;
        kind.value.i = type;
        *work = OpenSelectWindow(kind, item, 1, false, false);
    }
}

/** Opens the select window of kind `type`, SELECT_VALUE_NULL or a number. */
SelectWork* OpenSelectIndexWindow(s32 type, bool restoreCursor) {
    SelectValue kind;
    if (type == SELECT_VALUE_NULL) {
        kind.type = SELECT_VALUE_NULL;
        kind.value.i = 0;
        return OpenSelectWindow(kind, 0, 1, false, restoreCursor);
    }
    kind.type = SELECT_VALUE_INT;
    kind.value.i = type;
    return OpenSelectWindow(kind, 0, 1, false, restoreCursor);
}

/**
 * Opens the window that chooses one of `items` the first time, then tells whether a choice was made: `item`
 * and `cursor` are the item and its row.
 */
s32 RunItemSelectWindow(bool create, void** work, const s32* items, s32* item, s32* cursor, std::string title) {
    if (create) {
        s32 add = FindSelectItem(title);
        SelectValue kind;
        kind.type = SELECT_VALUE_LIST;
        kind.value.list = items;
        *work = OpenSelectWindow(kind, add, 1, true, false);
    }
    SelectWork* select = GetSelectWork();
    u16 flags = select->flags;
    if (!(flags & WORK_DECIDED)) {
        *item = 0;
        return false;
    }
    if (flags & WORK_CANCELLED) {
        *item = -1;
    } else if (select->addItem != 0 && select->cursor == 0 && (flags & WORK_CAN_CANCEL)) {
        *item = select->addItem;
    } else {
        *item = static_cast<u16>(select->items[select->cursor].itemId);
        if (*item == 0) {
            return false;
        }
    }
    *cursor = GetSelectWork()->cursor;
    return 2;
}

/**
 * The kind of the window for AssignSelectLabel, which reads it only when the chosen row has a value: here the
 * type that RunSelectWindow was given, below the kind of the open window (RunOpenedSelectWindow).
 */
struct SelectKindOfType {
    s32 type;
    s32 operator()() const { return type; }
};
struct SelectKindOfWork {
    s32 operator()() const { return GetSelectWork()->getKindIndex(); }
};

/**
 * Gives `label` the label of the chosen row: the item's id for an item row, the string itself for the informer's
 * news and Luigi's stories, "" when nothing was chosen. For Keti's news it keeps the label as it is.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
template <typename GetKind>
static inline __attribute__((always_inline)) void AssignSelectLabel(const SelectValue* results, s32 state,
                                                                    std::string* label, GetKind getKind) {
    if (state != -1) {
        s32 value = 0;
        if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
            results[1].type == SELECT_VALUE_STRING) {
            value = results[1].value.i;
        } else if (results[1].type == SELECT_VALUE_FLOAT) {
            value = results[1].value.f;
        }
        if (value != 0) {
            s32 kind = getKind();
            if (kind == WINMGR_SELECT_MODE_JOHOYAPERFECT || kind == WINMGR_SELECT_MODE_LUIGI) {
                const char* str = nullptr;
                if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
                    results[1].type == SELECT_VALUE_STRING) {
                    str = reinterpret_cast<const char*>(results[1].value.i);
                }
                label->assign(str);
            } else if (kind != WINMGR_SELECT_MODE_JOHOYAKETI) {
                s32 itemId = 0;
                if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
                    results[1].type == SELECT_VALUE_STRING) {
                    itemId = results[1].value.i;
                } else if (results[1].type == SELECT_VALUE_FLOAT) {
                    itemId = results[1].value.f;
                }
                label->assign(wld::fld::data::GetItemData(itemId)->id);
            }
        } else {
            label->assign("");
        }
    } else {
        label->assign("");
    }
}

/**
 * Opens the selection window of kind `type` the first time, then tells whether a choice was made: `index` and
 * `label` are the item chosen.
 */
s32 RunSelectWindow(bool create, void** work, s32 type, s32* index, std::string* label, bool restoreCursor) {
    SelectWork* select;
    SelectValue kind;
    if (create) {
        if (type == SELECT_VALUE_NULL) {
            kind.type = SELECT_VALUE_NULL;
            kind.value.i = 0;
            select = OpenSelectWindow(kind, 0, 1, true, restoreCursor);
        } else {
            kind.type = SELECT_VALUE_INT;
            kind.value.i = type;
            select = OpenSelectWindow(kind, 0, 1, true, restoreCursor);
        }
        *work = select;
    } else {
        select = static_cast<SelectWork*>(*work);
    }
    SelectValue results[16];
    for (SelectValue& result : results) {
        result.type = SELECT_VALUE_INT;
        result.value.i = 0;
    }
    s32 state = GetSelectResult(select, results);
    *index = state;
    s32 ret = state;
    if (state != 0) {
        AssignSelectLabel(results, state, label, SelectKindOfType{type});
        s32 kindType = results[1].type;
        s32 current = *index;
        if (kindType == SELECT_VALUE_INT && current != -1) {
            *index = results[1].value.i;
        }
        ret = 2;
    }
    return ret;
}

/** RunSelectWindow for a window that is open already: tells whether a choice was made and stores it. */
s32 RunOpenedSelectWindow(bool create, void** work, s32* index, std::string* label) {
    if (create) {
        SelectWork* select = GetSelectWork();
        select->flags &= ~(WORK_DECIDED | WORK_CANCELLED | WORK_CLOSED | WORK_PRESS_Y);
        if (select->step >= SELECT_STEP_SELECT) {
            select->step = SELECT_STEP_SHOW_CURSOR;
        }
    }
    SelectValue results[16];
    for (SelectValue& result : results) {
        result.type = SELECT_VALUE_INT;
        result.value.i = 0;
    }
    s32 state = GetSelectResult(*work, results);
    *index = state;
    s32 ret = state;
    if (state != 0) {
        AssignSelectLabel(results, state, label, SelectKindOfWork{});
        s32 kindType = results[1].type;
        s32 current = *index;
        if (kindType == SELECT_VALUE_INT && current != -1) {
            *index = results[1].value.i;
        }
        ret = 2;
    }
    return ret;
}

/** Opens a counter of coins, shine sprites or star pieces. */
void OpenCounter(s32 kind, CounterWork** work) {
    g_CounterWork.kind = kind;
    s32 index;
    CounterEntry* entry = g_CounterEntries;
    // The first free entry.
    // FAKE: the flag is read as a byte and compared with 1, as in the original; a bool is tested by its lowest bit.
    s32 count = *reinterpret_cast<const u8*>(&g_CounterReady) == 1 ? COUNTER_ENTRY_COUNT : 0;
    for (index = 0; index < count; index++, entry++) {
        if (!(entry->flags & COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    // BUG: when no entry is free, the one after the last is written.
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = 0;
    entry->timer = 0;
    entry->desc = &s_CounterDesc;
    entry->rect[0] = s_CounterDesc.rect[0];
    entry->rect[1] = s_CounterDesc.rect[1];
    entry->rect[2] = s_CounterDesc.rect[2];
    entry->rect[3] = s_CounterDesc.rect[3];
    entry->priority = 0;
    entry->work = nullptr;
    entry->param = 0;
    g_CounterWork.entry = index;
    g_CounterWork.frame = 0;
    // FAKE: the empty asm in each branch keeps the three addresses apart; without it the compiler makes
    // a table of offsets of them.
    {
        const s16* src;
        if (kind == COUNTER_COIN) {
            src = &pouch::g_PouchData->coin;
            FAKE_VALUE(src);
        } else if (kind == COUNTER_STAR_PIECE) {
            src = &pouch::g_PouchData->starPiece;
            FAKE_VALUE(src);
        } else if (kind == COUNTER_SHINE) {
            src = &pouch::g_PouchData->superCoin;
            FAKE_VALUE(src);
        } else {
            goto noValue;
        }
        g_CounterWork.value = *src;
    }
noValue:
    CounterEntry& counter = g_CounterEntries[index];
    if (counter.flags & COUNTER_ENTRY_ACTIVE) {
        counter.work = &g_CounterWork;
    }
    s32 openedIndex = g_CounterWork.entry;
    CounterEntry& opened = g_CounterEntries[openedIndex];
    if (opened.flags & COUNTER_ENTRY_ACTIVE) {
        opened.state = COUNTER_STATE_OPEN;
        opened.timer = 0;
        opened.param = 0;
        opened.text.clear();
    }
    *work = &g_CounterWork;
}

/** An identity matrix kept in a variable. */
inline const nn::util::MatrixRowMajor4x3f& CounterIdentityMtx() {
    static const nn::util::MatrixRowMajor4x3f s_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    return s_Mtx;
}

/** Moves the counter's number towards the pouch's and shows it. */
void CounterDisp(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    CounterWork* work = static_cast<CounterWork*>(entry->work);
    s32 target;
    if (work->kind == COUNTER_COIN) {
        target = pouch::g_PouchData->coin;
    } else if (work->kind == COUNTER_SHINE) {
        target = pouch::g_PouchData->superCoin;
    } else if (work->kind == COUNTER_STAR_PIECE) {
        target = pouch::g_PouchData->starPiece;
    }
    for (s32 i = 0; i < 4; i++) {
        (void)CounterIdentityMtx();
    }
    s32 diff = target - work->value;
    if (diff != 0) {
        u32 range = diff + 9u;
        s32 step = work->value < target ? 1 : -1;
        if (range > 18) {
            step = diff / 10;
        }
        s32 frame = work->frame;
        if (frame & 1) {
            work->value += step;
            StatusValues values;
            GetStatusValues(&values);
            g_StatusWork.shown.coin = values.coin;
            frame = work->frame;
        }
        work->frame = (frame + 1) % 1200;
        if (step > 0) {
            snd::se::Play("", "SE_SYS_Coin_Get", snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (step < 0 && work->kind != COUNTER_STAR_PIECE) {
            snd::se::Play("", work->kind == COUNTER_SHINE ? "SE_SYS_Shine_Pay" : "SE_SYS_Coin_Pay",
                          snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (g_CounterSEWait == 0) {
            g_CounterSEWait = 7;
        }
    }
    if (g_CounterSEWait > 0) {
        g_CounterSEWait--;
    }
}

/** One frame of every open entry: its opening, its own frame function and its closing. */
void CounterMain() {
    // FAKE: the flag is read as a 1-bit integer, so that only its lowest bit is tested.
    if (!*reinterpret_cast<const unsigned _ExtInt(1)*>(&g_CounterReady)) {
        return;
    }
    CounterEntry* entry = g_CounterEntries;
    for (s32 i = 0; i < (*reinterpret_cast<const unsigned _ExtInt(1)*>(&g_CounterReady) ? COUNTER_ENTRY_COUNT : 0);
         i++, entry++) {
        if (!(entry->flags & COUNTER_ENTRY_ACTIVE)) {
            continue;
        }
        static s32 s_Frames = pouch::g_PouchData->statusBlinkTime * 8 / 60;
        entry->flags |= COUNTER_ENTRY_ANIMATING;
        switch (entry->desc->openStyle) {
        case COUNTER_OPEN_SLIDE:
            switch (entry->state) {
            case COUNTER_STATE_IDLE:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->offset = IntplValue(30.0f, 0.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->scale = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->timer++;
                entry->alpha = 0xff;
                if (entry->timer > s_Frames) {
                    entry->state = COUNTER_STATE_IDLE;
                }
                break;
            case COUNTER_STATE_CLOSE:
                entry->offset = IntplValue(0.0f, 30.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->scale = IntplValue(1.0f, 0.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->timer++;
                entry->alpha = 0xff;
                if (entry->timer > s_Frames) {
                    entry->flags &= ~COUNTER_ENTRY_SHOWN;
                    entry->state = COUNTER_STATE_IDLE;
                    if (entry->flags & COUNTER_ENTRY_CLOSING) {
                        entry->flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
                break;
            }
            break;
        case COUNTER_OPEN_FADE:
            switch (entry->state) {
            case COUNTER_STATE_IDLE:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->offset = 0.0f;
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->scale = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->alpha = IntplValue(0.0f, 255.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->timer++;
                if (entry->timer > s_Frames) {
                    entry->state = COUNTER_STATE_IDLE;
                }
                break;
            case COUNTER_STATE_CLOSE:
                entry->scale = 1.0f;
                entry->offset = 0.0f;
                entry->alpha = IntplValue(255.0f, 0.0f, math::MOVE_TYPE_TRIPLE_SIN, entry->timer, s_Frames, false);
                entry->timer++;
                if (entry->timer > s_Frames) {
                    entry->flags &= ~COUNTER_ENTRY_SHOWN;
                    entry->state = COUNTER_STATE_IDLE;
                    if (entry->flags & COUNTER_ENTRY_CLOSING) {
                        entry->flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
                break;
            }
            break;
        case COUNTER_OPEN_AT_ONCE:
            switch (entry->state) {
            case COUNTER_STATE_IDLE:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->alpha = 0xff;
                entry->offset = 0.0f;
                entry->state = COUNTER_STATE_IDLE;
                entry->scale = 1.0f;
                break;
            case COUNTER_STATE_CLOSE:
                entry->flags &= ~COUNTER_ENTRY_SHOWN;
                entry->alpha = 0xff;
                entry->offset = 0.0f;
                entry->state = COUNTER_STATE_IDLE;
                entry->scale = 1.0f;
                if (entry->flags & COUNTER_ENTRY_CLOSING) {
                    entry->flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                }
                break;
            }
            break;
        }
        if (entry->desc->main != nullptr) {
            entry->desc->main(entry);
        }
        if (entry->flags & COUNTER_ENTRY_SHOWN) {
            // The window's matrix, a rotation about z by the offset. Nothing uses it: only the
            // GameCube version drew with it.
            math::Mtx43 mtx;
            mtx.SetRotateAxis('z', entry->offset);
            static_cast<void>(math::Mtx43::Identity());
            if (entry->desc->disp != nullptr) {
                entry->desc->disp(entry);
            }
        }
    }
}

/** Shows the entry's text in the explanation window. */
void HelpDraw(CounterEntry* entry) {
    const char* text = entry->text.c_str();
    if (strcmp(text, "msg_lottery_number") == 0) {
        char buffer[0x400];
        sprintf(buffer, text, pouch::g_PouchData->lottery.buynum);
    } else if (Explain* explain = g_Manager->m_Explain) {
        explain->m_NeedBp = -1;
        explain->m_ShowHands = false;
        explain->m_ShowShine = false;
        explain->setTexts(nullptr, text, "", "");
        explain->updateTexts();
    }
    // The GameCube version drew the scroll arrows here; only the tests of their timing are left.
    if (entry->lines < 3) {
        return;
    }
    if (entry->scroll == 0) {
        if ((pouch::g_PouchData->vCount & 0x1c) <= 0x13) {
            static_cast<void>(math::Mtx43::Identity());
            static_cast<void>(math::Mtx43::Identity());
        }
    } else if (entry->scroll + 2 == entry->lines) {
        if ((pouch::g_PouchData->vCount & 0x1c) <= 0x13) {
            static_cast<void>(math::Mtx43::Identity());
            static_cast<void>(math::Mtx43::Identity());
        }
    } else {
        if ((pouch::g_PouchData->vCount & 0x1c) <= 0x13) {
            static_cast<void>(math::Mtx43::Identity());
            static_cast<void>(math::Mtx43::Identity());
            static_cast<void>(math::Mtx43::Identity());
            static_cast<void>(math::Mtx43::Identity());
        }
    }
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
}

s32 SelectCompType(const void* a, const void* b);
s32 SelectCompStarPiece(const void* a, const void* b);
s32 SelectCompBteresa(const void* a, const void* b);
void SelectMain();
void SelectDisp();
void SelectHelpMain();
void HelpMain(CounterEntry* entry);
void SetSelectItemHelp(CounterEntry* entry);
void SelectPartyMain(CounterEntry* entry);
void SelectPartyHelp(CounterEntry* entry);
void SelectMarioMain(CounterEntry* entry);
void SelectMarioHelp(CounterEntry* entry);
void SelectTitleDisp();

namespace {

/** The seven partners in the select window's row order (GC party_id). */
const u16 s_PartyIds[7] = {pouch::PARTY_CHRISTINE, pouch::PARTY_NOKOTARO, pouch::PARTY_CLOUD,  pouch::PARTY_YOSHI,
                           pouch::PARTY_VIVIAN,    pouch::PARTY_BARREL,   pouch::PARTY_CHUCHULINA};

}  // namespace

/** Pointers to Mario's max HP/FP/BP stored by OpenSelectWindow for GetSelectResult. */
__attribute__((visibility("hidden"))) s16* s_MarioStats[3];

namespace {

/** The counter entries that a kind of select window opens: the list, the title and, with three, the help text. */
struct SelectDesc {
    u16 count;
    const CounterDesc* descs;
};

// Several of the functions take no entry, but the table calls them all with one.
#define COUNTER_CB(fn) reinterpret_cast<void (*)(CounterEntry*)>(fn)

const CounterDesc s_ItemWindowDescs[3] = {
    {COUNTER_OPEN_SLIDE, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectDisp)},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {COUNTER_OPEN_SLIDE, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SetSelectItemHelp},
};

const CounterDesc s_PartyWindowDescs[3] = {
    {COUNTER_OPEN_SLIDE, 4, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), SelectPartyMain},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {COUNTER_OPEN_SLIDE, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SelectPartyHelp},
};

const CounterDesc s_MarioWindowDescs[3] = {
    {COUNTER_OPEN_SLIDE, 5, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), SelectMarioMain},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {COUNTER_OPEN_SLIDE, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SelectMarioHelp},
};

const CounterDesc s_BadgeShopDescs[3] = {
    {COUNTER_OPEN_SLIDE, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectDisp)},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {COUNTER_OPEN_SLIDE, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SetSelectItemHelp},
};

const CounterDesc s_PerfectDescs[2] = {
    {COUNTER_OPEN_SLIDE, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

const CounterDesc s_NewsDescs[2] = {
    {COUNTER_OPEN_SLIDE, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

const CounterDesc s_TitleOnlyDescs[2] = {
    {COUNTER_OPEN_SLIDE, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {COUNTER_OPEN_AT_ONCE, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

#undef COUNTER_CB

/** The entries of each kind of select window, in the order of WINMGR_SELECT_*. */
const SelectDesc s_SelectDescs[29] = {
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_PartyWindowDescs},
    {3, s_PartyWindowDescs},
    {3, s_PartyWindowDescs},
    {3, s_MarioWindowDescs},
    {3, s_MarioWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_BadgeShopDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_BadgeShopDescs},
    {2, s_PerfectDescs},
    {2, s_NewsDescs},
    {2, s_TitleOnlyDescs},
    {2, s_NewsDescs},
    {2, s_NewsDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
    {3, s_ItemWindowDescs},
};

/** Reads a SelectValue as an integer index/value (including SELECT_VALUE_LIST pointers). */
inline s32 GetKindValue(const SelectValue& val) {
    if (val.type == SELECT_VALUE_INT) {
        return static_cast<s32>(val.value.i);
    } else if (val.type == SELECT_VALUE_FLOAT) {
        return static_cast<s32>(val.value.f);
    } else if (val.type == SELECT_VALUE_STRING || val.type == SELECT_VALUE_LIST) {
        return val.value.i;
    } else {
        return 0;
    }
}

/**
 * Checks whether a SelectValue equals `target` (comparing 64 bits for STRING/LIST, 32 bits for INT/FLOAT).
 */
inline bool IsKindValue(const SelectValue& val, s32 target) {
    if (val.type == SELECT_VALUE_INT) {
        return static_cast<s32>(val.value.i) == target;
    }
    if (val.type == SELECT_VALUE_FLOAT) {
        return static_cast<s32>(val.value.f) == target;
    }
    if (val.type != SELECT_VALUE_STRING && val.type != SELECT_VALUE_LIST) {
        return target == 0;
    }
    // A string or list is compared by its address.
    return val.value.string == reinterpret_cast<const char*>(static_cast<intptr_t>(target));
}

/** Sorts the items after the first one by type if the window's kind is `sortKind`. */
inline void SortItemsOfKind(SelectWork* work, const SelectValue& kind, s32 sortKind) {
    if (IsKindValue(kind, sortKind) && work->itemCount > 2) {
        qqsort(&work->items[1], work->itemCount - 1, sizeof(SelectWork::Item), SelectCompType);
    }
}

/** The two bits of badge `index` in `bits`: 0 for none, else how the shop holds it (badgeshop::GetKind). */
inline s32 GetBadgeKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    s32 shift = slot * 2;
    u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
    return (bits[(s16)index / 4] & mask) >> shift;
}

/** Allocates and initializes a free counter window entry for a select window component. */
inline s32 OpenWindowEntry(const CounterDesc* desc, CounterEntry* entries, unsigned _ExtInt(1) counterReady) {
    s32 index = 0;
    CounterEntry* entry = entries;
    s32 count = counterReady ? COUNTER_ENTRY_COUNT : 0;
    for (index = 0; index < count; index++, entry++) {
        if (!(entry->flags & COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = COUNTER_STATE_IDLE;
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

/** Finds the first row of `shopName` in wld::fld::data::s_UIShopData (and optionally its row count). */
inline const wld::fld::data::UIShopData* FindShopStart(const char* shopName, s32* outCount = nullptr) {
    const wld::fld::data::UIShopData* table = nullptr;
    wld::res::ResElf* uiElf = ::g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (uiElf->m_File != nullptr) {
        table = static_cast<const wld::fld::data::UIShopData*>(
            uiElf->getSymbol("wld::fld::data::s_UIShopData"));
        if (table != nullptr) {
            while (table->shop == nullptr || std::strcmp(table->shop, shopName) != 0) {
                table++;
            }
            if (outCount != nullptr) {
                const char* firstShop = table->shop;
                s32 count = 0;
                for (const wld::fld::data::UIShopData* p = table;
                     p->shop == nullptr ||
                     (std::strcmp(p->shop, "END") != 0 && std::strcmp(p->shop, firstShop) == 0);
                     p++) {
                    count++;
                }
                *outCount = count;
            }
        }
    }
    return table;
}

}  // namespace

/**
 * Opens the selection window `kind` and fills its list: `addItem` comes first unless it is 0, B cancels with
 * `canCancel`, the window closes by itself after the choice with `closesOnDecide`, and `restoreCursor` keeps the
 * cursor and scroll of the last one.
 */
SelectWork* OpenSelectWindow(const SelectValue& kind, s32 addItem, s32 canCancel, bool closesOnDecide,
                             bool restoreCursor) {
    SelectWork* work = GetSelectWork();
    if (restoreCursor) {
        s32 savedCursor = work->cursor;
        s32 savedTop = work->top;
        f32 savedCursorX = work->cursorPos.x;
        f32 savedCursorY = work->cursorPos.y;
        f32 savedScroll = work->scroll;
        ResetSelectWork(work);
        work->cursor = savedCursor;
        work->top = savedTop;
        work->cursorPos.x = savedCursorX;
        work->cursorPos.y = savedCursorY;
        work->scroll = savedScroll;
    } else {
        ResetSelectWork(work);
    }
    work->closesOnDecide = false;
    if (g_Manager->m_SelectWindow->m_BuildStep == SELECT_BUILD_IDLE) {
        g_Manager->m_SelectWindow->m_BuildStep = SELECT_BUILD_ROWS;
    }
    work->closesOnDecide = closesOnDecide;
    u32 kindType = kind.type;
    s64 kindValue = kind.value.i;
    work->kind.type = kindType;
    work->kind.value.i = kindValue;

    s32 descIndex;
    if (kind.type == SELECT_VALUE_INT) {
        descIndex = static_cast<s32>(kind.value.i);
    } else if (kind.type == SELECT_VALUE_FLOAT) {
        descIndex = static_cast<s32>(kind.value.f);
    } else if (kind.type == SELECT_VALUE_STRING) {
        descIndex = static_cast<s32>(kind.value.i);
    } else {
        descIndex = 0;
    }
    work->addItem = addItem;
    if (canCancel != 0) {
        work->flags |= WORK_CAN_CANCEL;
    }
    if (descIndex < 0) {
        descIndex = 0;
    }

    const SelectDesc& desc = s_SelectDescs[descIndex];
    const CounterDesc* descs = desc.descs;
    work->entryCount = desc.count;
    CounterEntry* entries = g_CounterEntries;
    // FAKE: the flag is read as a 1-bit integer, as in CounterMain.
    unsigned _ExtInt(1) counterReady = *reinterpret_cast<const unsigned _ExtInt(1)*>(&g_CounterReady);
    for (s32 i = 0; i < work->entryCount; i++) {
        s32 entryIdx = OpenWindowEntry(&descs[i], entries, counterReady);
        work->entries[i] = entryIdx;
        if (entries[entryIdx].flags & COUNTER_ENTRY_ACTIVE) {
            entries[entryIdx].work = work;
        }
    }

    work->cursorPos.x = static_cast<f32>(descs[0].rect[0]);
    work->cursorPos.y = static_cast<f32>(descs[0].rect[1] - 54);

    switch (GetKindValue(kind)) {
    case WINMGR_SELECT_KEYITEM: {
        work->itemCount = 0;
        if (addItem != 0) {
            work->items[work->itemCount++].itemId = addItem;
        }
        for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->keyItems[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                bool hidden = false;
                for (s32 j = 0; j < static_cast<s32>(sizeof(g_HiddenKeyItems) / sizeof(g_HiddenKeyItems[0])); j++) {
                    if (wld::fld::data::GetItemIndex(g_HiddenKeyItems[j]) == static_cast<u16>(id)) {
                        hidden = true;
                        break;
                    }
                }
                if (!hidden) {
                    work->items[work->itemCount++].itemId = id;
                }
            }
        }
        break;
    }
    case WINMGR_SELECT_ITEM:
    case WINMGR_SELECT_ITEM_DISCARD: {
        work->itemCount = 0;
        if (addItem != 0) {
            work->items[work->itemCount++].itemId = addItem;
        }
        for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveItems[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                SelectWork::Item& item = work->items[work->itemCount];
                item.itemId = id;
                item.pouchIndex = i;
                work->itemCount++;
            }
        }
        SortItemsOfKind(work, kind, WINMGR_SELECT_ITEM_DISCARD);
        break;
    }
    case WINMGR_SELECT_BADGE:
    case WINMGR_SELECT_BADGE_DISCARD: {
        work->itemCount = 0;
        if (addItem != 0) {
            work->items[work->itemCount++].itemId = addItem;
        }
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveBadges[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                s32 kindIdx = work->getKindIndex();
                if (kindIdx == WINMGR_SELECT_BADGE_DISCARD || kindIdx == WINMGR_SELECT_MODE_BADGESELL) {
                    s32 equipped = static_cast<u16>(
                        wld::fld::data::GetItemIndex(std::string(g_PouchData->equipBadges[i]).c_str()));
                    if (static_cast<u16>(id) == equipped) {
                        work->items[work->itemCount].flags |= ITEM_EQUIPPED;
                    }
                }
                SelectWork::Item& item = work->items[work->itemCount];
                item.itemId = id;
                item.pouchIndex = i;
                work->itemCount++;
            }
        }
        SortItemsOfKind(work, kind, WINMGR_SELECT_BADGE_DISCARD);
        break;
    }
    case WINMGR_SELECT_SHOP_SELL:
    case WINMGR_SELECT_SHOP_LEAVE:
    case WINMGR_SELECT_ITEM_COOK: {
        work->itemCount = 0;
        for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveItems[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                work->items[work->itemCount++].itemId = id;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompType);
        break;
    }
    case WINMGR_SELECT_SHOP_RECEIVE: {
        work->itemCount = 0;
        if (addItem != 0) {
            work->items[work->itemCount++].itemId = addItem;
        }
        for (s32 i = 0; i < pouch::KEEP_ITEM_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->keepItems[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                work->items[work->itemCount++].itemId = id;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompType);
        break;
    }
    case WINMGR_SELECT_MODE_PARTYSELECT:
    case WINMGR_SELECT_MODE_PARTYUP: {
        work->itemCount = 0;
        for (s32 i = 0; i < 7; i++) {
            if (g_PouchData->party[s_PartyIds[i]].joined) {
                work->items[work->itemCount].itemId = i;
                if (!pouch::g_Switch->getGswf("GSWF_GOR_01_POWERUPYA_USTONE")) {
                    if (g_PouchData->party[s_PartyIds[i]].lv > 0) {
                        work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
                    }
                } else {
                    if (g_PouchData->party[s_PartyIds[i]].lv >= 2) {
                        work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
                    }
                }
                work->itemCount++;
            }
        }
        break;
    }
    case WINMGR_SELECT_MODE_PARTYDOWN: {
        work->itemCount = 0;
        for (s32 i = 0; i < 7; i++) {
            u16 id = s_PartyIds[i];
            if (g_PouchData->party[id].joined && g_Manager->m_SelectWindow->m_Arg != id) {
                work->items[work->itemCount].itemId = i;
                if (g_PouchData->party[id].lv == 0) {
                    work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
                }
                work->itemCount++;
            }
        }
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELUP: {
        s_MarioStats[0] = &g_PouchData->maxHpBase;
        s_MarioStats[1] = &g_PouchData->maxFpBase;
        s_MarioStats[2] = &g_PouchData->maxBp;
        static const s16 s_MinStats[3] = {5, 5, 3};
        static const s16 s_MaxStats[3] = {195, 195, 96};
        for (s32 i = 0; i < 3; i++) {
            work->items[i].itemId = i;
            s32 atMin = 0;
            for (s32 j = 0; j < 3; j++) {
                if (j != i && *s_MarioStats[j] <= s_MinStats[j]) {
                    atMin++;
                }
            }
            if (atMin == 2 || *s_MarioStats[i] > s_MaxStats[i]) {
                work->items[i].flags = work->items[i].flags |
                    (*s_MarioStats[i] > s_MaxStats[i] ? ITEM_UNSELECTABLE | ITEM_STAT_MAX : ITEM_UNSELECTABLE);
            }
        }
        work->itemCount = 3;
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELDOWN: {
        s_MarioStats[0] = &g_PouchData->maxHpBase;
        s_MarioStats[1] = &g_PouchData->maxFpBase;
        s_MarioStats[2] = &g_PouchData->maxBp;
        work->itemCount = 0;
        if (g_Manager->m_SelectWindow->m_Arg != 0) {
            work->items[work->itemCount].itemId = 0;
            if (*s_MarioStats[0] <= 5) {
                work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
            }
            work->itemCount++;
        }
        if (g_Manager->m_SelectWindow->m_Arg != 1) {
            work->items[work->itemCount].itemId = 1;
            if (*s_MarioStats[1] <= 5) {
                work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
            }
            work->itemCount++;
        }
        if (g_Manager->m_SelectWindow->m_Arg != 2) {
            work->items[work->itemCount].itemId = 2;
            if (*s_MarioStats[2] <= 3) {
                work->items[work->itemCount].flags |= ITEM_UNSELECTABLE;
            }
            work->itemCount++;
        }
        break;
    }
    case WINMGR_SELECT_MODE_BADGEBUY: {
        work->itemCount = 0;
        for (s64 i = 0; i != 0x200; i++) {
            s32 count = GetBadgeKind(g_PouchData->badgeShopWork.badgeTableThrow, i);
            s32 bargainCount = 0;
            for (s32 j = 0; j < badgeshop::g_Data->badgeSpecialSu; j++) {
                if (badgeshop::g_Data->badgeTableBargain[badgeshop::g_Data->badgeSpecialSu + j].itemNo ==
                    static_cast<s32>(i)) {
                    bargainCount++;
                }
            }
            count -= bargainCount;
            for (s32 j = 0; j < count; j++) {
                if (work->itemCount >= 300) {
                    break;
                }
                work->items[work->itemCount++].itemId = i;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompType);
        break;
    }
    case WINMGR_SELECT_MODE_BADGESELL: {
        work->itemCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveBadges[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                s32 equipped = static_cast<u16>(
                    wld::fld::data::GetItemIndex(std::string(g_PouchData->equipBadges[i]).c_str()));
                if (static_cast<u16>(id) == equipped) {
                    work->items[work->itemCount].flags |= ITEM_EQUIPPED;
                }
                work->items[work->itemCount].itemId = id;
                work->items[work->itemCount].pouchIndex = i;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompType);
        break;
    }
    case WINMGR_SELECT_MODE_BADGECHANGE: {
        wld::fld::data::GetShopItemCount("badge_starmaniac_table");
        work->itemCount = 0;
        for (s64 i = 0; i != 0x200; i++) {
            if (GetBadgeKind(g_PouchData->badgeShopWork.badgeTableStarmaniac, i) != 0) {
                work->items[work->itemCount].itemId = i;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompStarPiece);
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURUCHANGE: {
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru_table");
        s32 shopCount = 0;
        if (shopData != nullptr) {
            const char* firstShop = shopData->shop;
            for (const wld::fld::data::UIShopData* p = shopData;
                 p->shop == nullptr || (std::strcmp(p->shop, "END") != 0 && std::strcmp(p->shop, firstShop) == 0);
                 p++) {
                shopCount++;
            }
        }
        work->itemCount = 0;
        for (s32 i = 0; i < 4; i++) {
            char flag[128];
            std::sprintf(flag, "GSW_GOR_BOTAKURU0_%d", i);
            s32 slot = pouch::g_Switch->getGsw(flag);
            if (slot < shopCount) {
                const wld::fld::data::UIShopData& entry = shopData[slot];
                s32 itemId = wld::fld::data::GetItemIndex(entry.item);
                s32 price = entry.price;
                work->items[work->itemCount].itemId = itemId;
                if (price <= 0) {
                    price = wld::fld::data::GetItemTable()[itemId].price *
                            static_cast<s32>(GetParameter("GOR_SHOP_PRICE_PARAM", 0)->m_Float) / 10;
                }
                work->items[work->itemCount].value = price;
                work->itemCount++;
            }
        }
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU100: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru100_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru100_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            work->items[work->itemCount].itemId = itemId;
            s32 price;
            if (entry.price > 0) {
                price = entry.price;
            } else {
                s32 itemPrice = wld::fld::data::GetItemTable()[itemId].price;
                s32 floor = pouch::g_Switch->getGsw("GSW_JON_FLOOR");
                price = itemPrice * (floor + static_cast<s32>(GetParameter("JON_SHOP_PRICE_PARAM", 0)->m_Float)) / 10;
            }
            s32 maxPrice = static_cast<s32>(GetParameter("JON_SHOP_PRICE_MAX", 0)->m_Float);
            if (price > maxPrice) {
                price = maxPrice;
            }
            work->items[work->itemCount].value = price;
            work->itemCount++;
        }
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU_WIN: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru_win_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru_win_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            s32 price = entry.price;
            work->items[work->itemCount].itemId = itemId;
            if (price <= 0) {
                price = wld::fld::data::GetItemTable()[itemId].price;
            }
            work->items[work->itemCount].value = price;
            work->itemCount++;
        }
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU_DOU: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru_dou_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru_dou_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            s32 price = entry.price;
            work->items[work->itemCount].itemId = itemId;
            if (price <= 0) {
                price = wld::fld::data::GetItemTable()[itemId].price;
            }
            work->items[work->itemCount].value = price;
            work->itemCount++;
        }
        break;
    }
    case WINMGR_SELECT_MODE_BTERESACHANGE: {
        wld::fld::data::GetShopItemCount("badge_bteresa_table");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_special");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_silver");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_gold");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_platinum");
        work->itemCount = 0;
        for (s32 i = 0; i != 0x200; i++) {
            if (badgeshop::GetKindAt(g_PouchData->badgeShopWork.badgeItemTableBteresa, i) != 0) {
                s32 price = badgeshop::GetBteresaPrice(i);
                work->items[work->itemCount].itemId = i;
                work->items[work->itemCount].value = price;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompBteresa);
        break;
    }
    case WINMGR_SELECT_MODE_JOHOYAPERFECT:
    case WINMGR_SELECT_MODE_LUIGI: {
        const pouch::JohoyaSaveData* save = reinterpret_cast<const pouch::JohoyaSaveData*>(johoya::g_Data.m_ReadFlags);
        const johoya::Flags* flags = reinterpret_cast<const johoya::Flags*>(
            work->getKindIndex() == WINMGR_SELECT_MODE_JOHOYAPERFECT ? save->johoyaTablePerfect
                                                                     : save->johoyaTableLuigi);
        work->itemCount = johoya::g_Data.m_Count;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
            if (johoya::GetFlag(flags, johoya::g_Data.m_Entries[i].m_No)) {
                work->items[i].flags |= ITEM_GRAY;
            }
        }
        break;
    }
    case WINMGR_SELECT_MODE_SEVENWONDERS: {
        work->itemCount = 7;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
        }
        break;
    }
    case WINMGR_SELECT_MODE_MOKORIM: {
        work->itemCount = 7;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
        }
        break;
    }
    case WINMGR_SELECT_MODE_JOHOYAKETI: {
        const johoya::NewsEntry* news = johoya::g_KetiNews;
        s32 itemCount = 0;
        if (news->code != nullptr) {
            s64 newsCount = 0;
            do {
                newsCount++;
            } while (news[newsCount].code != nullptr);
            for (s32 i = 0; i < newsCount; i++) {
                if (msg::GetReadFlag(news[i].code)) {
                    work->items[itemCount++].itemId = i;
                }
            }
        }
        work->itemCount = itemCount;
        break;
    }
    case WINMGR_SELECT_MODE_QUEST: {
        work->itemCount = gor_Irai::g_Work->m_Num;
        s32 itemCount = 0;
        for (s32 i = 0; i < work->itemCount; i++) {
            s32 no = gor_Irai::g_Work->m_List[i];
            char flag[128];
            std::sprintf(flag, "GSWF_IRI_COMP_%02d", no);
            if (!pouch::g_Switch->getGswf(flag)) {
                work->items[itemCount].itemId = no;
                if (pouch::g_Switch->getGsw("GSW_IRI_NUM") == no) {
                    work->items[itemCount].flags |= ITEM_ORDERED;
                }
                itemCount++;
            }
        }
        for (s32 i = 0; i < work->itemCount; i++) {
            s32 no = gor_Irai::g_Work->m_List[i];
            char flag[128];
            std::sprintf(flag, "GSWF_IRI_COMP_%02d", no);
            if (pouch::g_Switch->getGswf(flag)) {
                work->items[itemCount].itemId = no;
                work->items[itemCount].flags |= ITEM_CHECKED;
                itemCount++;
            }
        }
        break;
    }
    case WINMGR_SELECT_MODE_ACMASTER: {
        const wld::fld::data::UIAcMasterData* table = nullptr;
        wld::res::ResElf* uiElf = ::g_Wld->m_UiData.getAs<wld::res::ResElf>();
        if (uiElf->m_File != nullptr) {
            table = static_cast<const wld::fld::data::UIAcMasterData*>(
                uiElf->getSymbol("wld::fld::data::s_UIAcMasterData"));
        }
        s32 count = 0;
        s32 itemCount = 0;
        if (table != nullptr && table->name != nullptr) {
            for (const wld::fld::data::UIAcMasterData* data = table; data->name != nullptr; data++) {
                count++;
            }
            for (s32 i = 0; i < count; i++) {
                if (wld::fld::data::IsAcMasterOpen(i)) {
                    work->items[itemCount++].itemId = i;
                }
            }
        }
        work->itemCount = itemCount;
        break;
    }
    default: {
        if (kind.type == SELECT_VALUE_LIST) {
            const s32* list = kind.value.list;
            const s32* p = list;
            while (*p != -1) {
                p++;
            }
            work->itemCount = 0;
            if (addItem != 0) {
                work->items[work->itemCount++].itemId = addItem;
            }
            while (*list != -1) {
                work->items[work->itemCount++].itemId = *list++;
            }
        }
        break;
    }
    }
    return work;
}

/** The item table's entry of a row. */
static inline const wld::fld::item::ItemData& GetSelectItemData(const SelectWork::Item* item) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table[static_cast<u16>(item->itemId)];
}

/** Orders two rows by the kind of their items. */
s32 SelectCompType(const void* a, const void* b) {
    const SelectWork::Item* itemA = static_cast<const SelectWork::Item*>(a);
    const SelectWork::Item* itemB = static_cast<const SelectWork::Item*>(b);
    if (GetSelectItemData(itemA).kindOrder > GetSelectItemData(itemB).kindOrder) {
        return 1;
    }
    if (GetSelectItemData(itemA).kindOrder < GetSelectItemData(itemB).kindOrder) {
        return -1;
    }
    return 0;
}

/** Orders two rows by their price in star pieces, then by kind. */
s32 SelectCompStarPiece(const void* a, const void* b) {
    const SelectWork::Item* itemA = static_cast<const SelectWork::Item*>(a);
    const SelectWork::Item* itemB = static_cast<const SelectWork::Item*>(b);
    if (GetSelectItemData(itemA).starPiecePrice > GetSelectItemData(itemB).starPiecePrice) {
        return 1;
    }
    if (GetSelectItemData(itemA).starPiecePrice < GetSelectItemData(itemB).starPiecePrice) {
        return -1;
    }
    if (GetSelectItemData(itemA).kindOrder > GetSelectItemData(itemB).kindOrder) {
        return 1;
    }
    if (GetSelectItemData(itemA).kindOrder < GetSelectItemData(itemB).kindOrder) {
        return -1;
    }
    return 0;
}

/** Orders two rows by their price. */
s32 SelectCompBteresa(const void* a, const void* b) {
    const SelectWork::Item* itemA = static_cast<const SelectWork::Item*>(a);
    const SelectWork::Item* itemB = static_cast<const SelectWork::Item*>(b);
    if (itemA->value > itemB->value) {
        return 1;
    }
    if (itemA->value < itemB->value) {
        return -1;
    }
    return 0;
}


namespace {

/** Stores the integer `i` in a result of GetSelectResult. */
inline void SetSelectInt(SelectValue& value, s64 i) {
    value.type = SELECT_VALUE_INT;
    value.value.i = i;
}

/** Stores the text `string` in a result of GetSelectResult. */
inline void SetSelectString(SelectValue& value, const char* string) {
    value.type = SELECT_VALUE_STRING;
    value.value.string = string;
}

}  // namespace

/**
 * Writes what was chosen to `results`, by the kind of the window. 0 while nothing is chosen, -1 when it was
 * cancelled.
 */
// FAKE: weak: keeps it a function whose callers still pass `work`, although nothing here reads it.
__attribute__((weak)) s32 GetSelectResult(void* work, SelectValue* results) {
    (void)work;
    SelectWork* select = GetSelectWork();
    if (!(select->flags & WORK_DECIDED)) {
        return 0;
    }
    if (select->flags & WORK_CANCELLED) {
        return -1;
    }
    johoya::Flags* johoyaFlags = johoya::g_Data.m_ReadFlags;
    // FAKE: __builtin_constant_p is always 0 here, so itemId is `item`; the compiler learns that late and uses the
    // number where the original does.
    u16 item = static_cast<u16>(select->items[select->cursor].itemId);
    u16 itemId = __builtin_constant_p(item) ? 0 : item;
    s32 kind = select->getKindIndex();
    static const char* const s_StatNames[3] = {"ＨＰ", "ＦＰ", "ＢＰ"};
    static const s32 s_StatSteps[3] = {5, 5, 3};

    // The badge exchanges are written out one by one, although they do the same.
    switch (kind) {
    case WINMGR_SELECT_MODE_PARTYSELECT:
    case WINMGR_SELECT_MODE_PARTYUP:
    case WINMGR_SELECT_MODE_PARTYDOWN: {
        SetSelectInt(results[1], s_PartyIds[itemId]);
        // The rows stand in the order of s_PartyIds.
        const char* name = nullptr;
        switch (itemId) {
        case 0:
            name = "name_party0";
            break;
        case 1:
            name = "name_party1";
            break;
        case 2:
            name = "name_party4";
            break;
        case 3:
            name = g_PouchData->getYoshiName();
            break;
        case 4:
            name = "name_party5";
            break;
        case 5:
            name = "name_party2";
            break;
        case 6:
            name = "name_party6";
            break;
        default:
            break;
        }
        SetSelectString(results[3], name);
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELUP: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], s_StatNames[itemId]);
        SetSelectInt(results[5], *s_MarioStats[0]);
        SetSelectInt(results[6], *s_MarioStats[1]);
        SetSelectInt(results[7], *s_MarioStats[2]);
        SelectValue& target = results[5 + itemId];
        s32 step = s_StatSteps[itemId];
        if (target.type == SELECT_VALUE_INT) {
            target.value.i += step;
        } else if (target.type == SELECT_VALUE_FLOAT) {
            target.value.f += static_cast<f32>(step);
        }
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELDOWN: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[3], s_StatNames[itemId]);
        s32 step = s_StatSteps[itemId];
        SelectValue& target = results[5 + itemId];
        if (target.type == SELECT_VALUE_INT) {
            target.value.i -= step;
        } else if (target.type == SELECT_VALUE_FLOAT) {
            target.value.f -= static_cast<f32>(step);
        }
        break;
    }
    case WINMGR_SELECT_MODE_BADGEBUY: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].price);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BADGESELL: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].tradePrice);
        SetSelectInt(results[4], select->cursor);
        break;
    }
    case WINMGR_SELECT_MODE_BADGECHANGE: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].starPiecePrice);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURUCHANGE: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU100: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU_WIN: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BOTTAKURU_DOU: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_BTERESACHANGE: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case WINMGR_SELECT_MODE_JOHOYAPERFECT: {
        std::sprintf(johoya::g_Data.m_Label, "%s_%04d", johoya::g_Data.m_Prefix,
                     johoya::g_Data.m_Entries[itemId].m_No);
        johoya::g_Data.m_Index = itemId;
        SetSelectString(results[1], johoya::g_Data.m_Label);
        SetSelectString(results[2], johoya::g_PerfectNews[johoya::g_Data.m_Entries[itemId].m_No].title);
        SetSelectInt(results[3], 0);
        // Only the low 16 bits of GetFlag's result are tested.
        if (static_cast<s16>(johoya::GetFlag(johoyaFlags + johoya::FLAGS_PERFECT,
                                             johoya::g_Data.m_Entries[itemId].m_No))) {
            SetSelectInt(results[4], 0);
        } else {
            SetSelectInt(results[4], johoya::g_Data.m_Entries[itemId].m_Cost);
        }
        break;
    }
    case WINMGR_SELECT_MODE_LUIGI: {
        std::sprintf(johoya::g_Data.m_Label, "%s_%04d", johoya::g_Data.m_Prefix,
                     johoya::g_Data.m_Entries[itemId].m_No);
        johoya::g_Data.m_Index = itemId;
        SetSelectString(results[1], johoya::g_Data.m_Label);
        SetSelectString(results[2], johoya::g_Data.m_Entries[itemId].m_Title);
        SetSelectInt(results[3], johoya::g_Data.m_Entries[itemId].m_Kind);
        if (static_cast<s16>(
                johoya::GetFlag(johoyaFlags + johoya::FLAGS_LUIGI, johoya::g_Data.m_Entries[itemId].m_No))) {
            SetSelectInt(results[4], 0);
        } else {
            SetSelectInt(results[4], 1);
        }
        break;
    }
    case WINMGR_SELECT_MODE_SEVENWONDERS:
    case WINMGR_SELECT_MODE_MOKORIM:
        SetSelectInt(results[1], itemId);
        break;
    case WINMGR_SELECT_MODE_JOHOYAKETI:
        johoya::g_Data.m_Index = itemId;
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], johoya::g_PerfectNews[itemId].title);
        SetSelectInt(results[3], 0);
        if (msg::GetReadFlag(johoya::g_KetiNews[itemId].code)) {
            SetSelectInt(results[4], 0);
        } else {
            SetSelectInt(results[4], 1);
        }
        break;
    case WINMGR_SELECT_MODE_QUEST:
        SetSelectInt(results[1], itemId);
        gor_Irai::g_Wrk00 = itemId;
        break;
    case WINMGR_SELECT_MODE_ACMASTER:
        SetSelectInt(results[1], itemId);
        break;
    default:
        break;
    }
    return 1;
}

void PlaySelectDecideSE();

/** SelectWork::updateCursorPos, called as a function. */
// FAKE: a second declaration of it with another parameter type, so that it is not inlined.
void SelectWorkUpdateCursorPos(SelectWork* work, u32 immediate) asm("_ZN2ui3hud10SelectWork15updateCursorPosEb");

/** The positions of the window's first two rows, (0, 0, 0) while the window is not built. */
inline void GetRowPos(SelectWindow* window, math::Vec3& base, math::Vec3& row) {
    if (!window->m_WindowLayer.m_Parts.empty()) {
        gfx::lct::Locator* first = window->m_WindowLayer.findLocator("Lct_Pos_01");
        gfx::lct::Locator* second = window->m_WindowLayer.findLocator("Lct_Pos_02");
        base = first->m_WorldPos;
        row = second->m_WorldPos;
    } else {
        base = row = math::Vec3Static::Zero();
    }
}

/** One frame of the selection window's list: the cursor, the scroll and the decision. */
void SelectMain() {
    SelectWork* work = g_Manager->m_SelectWindow->m_Work;
    u32 repeat = pouch::g_PouchData->buttonRepeat[0];
    bool upRep = (repeat & WIN_KEY_PAD_UP) || (pouch::g_PouchData->stickRepeat[0] & WIN_KEY_STICK_UP);
    bool downRep = (repeat & WIN_KEY_PAD_DOWN) || (pouch::g_PouchData->stickRepeat[0] & WIN_KEY_STICK_DOWN);
    u32 trig = pouch::g_PouchData->buttonTrigger;
    bool upTrig = (trig & WIN_KEY_PAD_UP) || (pouch::g_PouchData->stickTrigger & WIN_KEY_STICK_UP);
    bool downTrig = (trig & WIN_KEY_PAD_DOWN) || (pouch::g_PouchData->stickTrigger & WIN_KEY_STICK_DOWN);

    auto updateScrollAndCursor = [&]() {
        f32 targetScroll = static_cast<f32>(work->top) * work->rowHeight;
        f32 scroll = work->scroll;
        f32 diff = targetScroll - scroll;
        if (diff > 300.0f) {
            scroll = targetScroll - 300.0f;
        } else if (diff < -300.0f) {
            scroll = targetScroll + 300.0f;
        }
        f32 nextScroll = scroll + (targetScroll - scroll) / 3.0f;
        if (__builtin_fabsf(targetScroll - nextScroll) <= 1.0f) {
            work->scroll = targetScroll;
        } else {
            work->scroll = nextScroll;
        }
        SelectWorkUpdateCursorPos(work, 0);
        g_Manager->m_SelectWindow->updateScrollBar();
    };

    switch (work->step) {
    case SELECT_STEP_OPEN: {
        CounterEntry* entries = g_CounterEntries;
        for (s32 i = 0; i < work->entryCount; i++) {
            CounterEntry& entry = entries[work->entries[i]];
            if (entry.flags & COUNTER_ENTRY_ACTIVE) {
                entry.state = COUNTER_STATE_OPEN;
                entry.timer = 0;
                entry.param = 0;
                entry.text.clear();
            }
        }
        if (work->entryCount < 3) {
        } else {
            CounterEntry& itemHelp = entries[work->itemHelpEntry];
            itemHelp.param = 0;
            itemHelp.text.clear();
        }
        snd::se::Play("", "SE_SYS_Window_Item_Open", snd::Fade(0.0f), 0.0f, 1.0f);
        if ((work->getKindIndex() & ~3) != WINMGR_SELECT_MODE_PARTYUP && pouch::g_PouchData->side == 0) {
            g_StatusWork.flags = (g_StatusWork.flags & ~0xfau) | STATUS_OPENED | STATUS_FORCE_OPEN;
        }
        SelectWindow* win = g_Manager->m_SelectWindow;
        if (!win->m_WindowLayer.m_Parts.empty() && win->m_WindowLayer.m_Model != nullptr) {
            win->m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        g_Manager->m_SelectWindow->hideRows();
        work->step++;
        break;
    }
    case SELECT_STEP_BUILD: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        if (win->m_Layer.m_Parts.empty() || win->m_WindowLayer.m_Parts.empty()) {
            return;
        }
        win->m_WindowLayer.show();
        win->m_WindowLayer.update();
        g_Manager->m_SelectWindow->hideRows();
        win->m_WindowLayer.playAnim(g_Manager->m_SelectWindow->getAnimName("In").c_str(), 0, false, false, false);
        win->m_Layer.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        s32 kind = work->getKindIndex();
        const UISelectWindowData* data = g_Manager->m_SelectWindow->m_Work->getWindowData();
        if (data->showsExplain) {
            if (Explain* explain = g_Manager->m_Explain) {
                explain->m_InRequested = true;
                explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                explain->m_HeldByMenu = false;
                explain->m_Shown = true;
                explain->m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
            }
        }
        bool showLine = (kind == WINMGR_SELECT_ITEM_DISCARD || kind == WINMGR_SELECT_BADGE_DISCARD);
        g_Manager->m_SelectWindow->m_ShowLine = showLine;
        win->m_WindowLayer.playAnim(showLine ? "Wdw_Select_Item_Line_On" : "Wdw_Select_Item_Line_Off", 3, false, false,
                                    false);
        g_Manager->m_SelectWindow->updateScrollAnim();
        SelectWindow* w = g_Manager->m_SelectWindow;
        GetRowPos(w, work->basePos, work->rowPos);
        work->rowHeight = work->basePos.get_y() - work->rowPos.get_y();
        g_Manager->m_SelectWindow->updateScrollBar();
        work->step++;
        break;
    }
    case SELECT_STEP_PLACE: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        if (!win->m_WindowLayer.m_Parts.empty()) {
            if (win->m_WindowLayer.m_Model != nullptr) {
                win->m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f)._v;
            }
        }
        SelectWindow* w = g_Manager->m_SelectWindow;
        GetRowPos(w, work->basePos, work->rowPos);
        work->rowHeight = work->basePos.get_y() - work->rowPos.get_y();
        work->hasLayout = true;
        work->step++;
        break;
    }
    case SELECT_STEP_WAIT_IN: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        GetRowPos(win, work->basePos, work->rowPos);
        work->rowHeight = work->basePos.get_y() - work->rowPos.get_y();
        SelectWindow* w = g_Manager->m_SelectWindow;
        if (!w->m_WindowLayer.m_Parts.empty()) {
            gfx::ModelAnim* anim = w->m_WindowLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                return;
            }
        }
        s32 title = work->titleEntry;
        if (g_CounterEntries[title].flags & COUNTER_ENTRY_ANIMATING) {
            return;
        }
        const UISelectWindowData* data = work->getWindowData();
        work->cursorPos.x = static_cast<f32>(data->offsetX) + work->basePos.get_x();
        work->cursorPos.y = work->basePos.get_y() - static_cast<f32>(work->cursor - work->top) * work->rowHeight;
        g_Manager->m_SelectWindow->updateRowSelect(work->cursor, -1);
        work->step++;
        break;
    }
    case SELECT_STEP_SHOW_CURSOR: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        win->m_Layer.show();
        win->m_Layer.update();
        const UISelectWindowData* data = g_Manager->m_SelectWindow->m_Work->getWindowData();
        if (data->showsExplain) {
            if (Explain* explain = g_Manager->m_Explain) {
                explain->m_InRequested = true;
                explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                explain->m_HeldByMenu = false;
                explain->m_Shown = true;
                explain->m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
            }
        }
        work->step++;
        break;
    }
    case SELECT_STEP_SELECT: {
        s32 prev = work->cursor;
        if (repeat & WIN_KEY_PAD_LEFT) {
            work->cursor -= 6;
        } else if (repeat & WIN_KEY_PAD_RIGHT) {
            work->cursor += 6;
        } else if (downRep) {
            work->cursor++;
        } else if (upRep) {
            work->cursor--;
        }
        s32 itemCount = work->itemCount;
        if (work->cursor >= itemCount) {
            if (prev == itemCount - 1) {
                // FAKE: a branch weight: it puts the code in the original's order.
                if (__builtin_expect_with_probability((downTrig || (trig & WIN_KEY_PAD_RIGHT)), 1, 0.55)) {
                    work->cursor = 0;
                    work->top = 0;
                } else {
                    work->cursor = prev;
                }
            }
        } else if (work->cursor < 0) {
            if (prev == 0) {
                // FAKE: a branch weight: it puts the code in the original's order.
                if (__builtin_expect_with_probability((upTrig || (trig & WIN_KEY_PAD_LEFT)), 1, 0.55)) {
                    work->cursor = itemCount - 1;
                    if (itemCount >= work->getWindowData()->rowCount) {
                        work->top = work->itemCount - work->getWindowData()->rowCount + 1;
                    }
                } else {
                    work->cursor = 0;
                }
            }
        }
        if (prev < work->cursor) {
            while (work->cursor - work->top > work->getWindowData()->rowCount - 3) {
                if (work->top >= work->itemCount - (work->getWindowData()->rowCount - 1)) {
                    work->cursor = work->itemCount - 1;
                    break;
                }
                work->top++;
            }
        } else if (prev > work->cursor) {
            while (work->cursor <= work->top) {
                s32 nextTop = work->top - 1;
                if (nextTop < 0) {
                    goto atTop;
                }
                work->top = nextTop;
            }
            goto moved;
        atTop:
            work->cursor = 0;
        }
    moved:
        if (prev != work->cursor) {
            g_Manager->m_SelectWindow->m_Layer.playAnim("Cursor_Finger1_Loop", 0, true, false, false);
            if (upTrig || downTrig) {
                g_Manager->m_SelectWindow->setSeenFlag(prev);
            }
            g_Manager->m_SelectWindow->updateRowSelect(work->cursor, prev);
            snd::se::Play("CmdUI", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (__builtin_fabsf(static_cast<f32>(work->top) * work->rowHeight - work->scroll) < 2.0f) {
            u32 decideMask = (work->getKindIndex() == WINMGR_SELECT_SHOP_RECEIVE) ? (WIN_KEY_A | WIN_KEY_Y) : WIN_KEY_A;
            if (pouch::g_PouchData->buttonTrigger & decideMask) {
                u16 itemFlags = work->items[prev].flags;
                g_Manager->m_SelectWindow->playRowAnim(prev, "Push", 1, -1);
                if (itemFlags & ITEM_DISABLED) {
                    snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    g_Manager->m_SelectWindow->setSelectValue(work->getKindIndex(), work->cursor);
                    if ((pouch::g_PouchData->buttonTrigger & (WIN_KEY_A | WIN_KEY_Y)) == WIN_KEY_Y) {
                        work->flags |= WORK_PRESS_Y;
                    }
                    PlaySelectDecideSE();
                    work->step++;
                }
            } else if ((pouch::g_PouchData->buttonTrigger & WIN_KEY_B) && (work->flags & WORK_CAN_CANCEL)) {
                snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                work->flags |= WORK_CANCELLED;
                work->step++;
            }
        }
        updateScrollAndCursor();
        return;
    }
    case SELECT_STEP_DECIDED: {
        if (!work->closesOnDecide) {
            s32 kind = work->getKindIndex();
            if (kind != WINMGR_SELECT_ITEM_DISCARD && kind != WINMGR_SELECT_BADGE_DISCARD) {
                g_Manager->m_Explain->out(1);
            }
            work->flags |= WORK_DECIDED;
        }
        updateScrollAndCursor();
        work->step++;
        break;
    }
    case SELECT_STEP_HOLD: {
        if (work->closesOnDecide) {
            work->step = SELECT_STEP_CLOSE;
        }
        updateScrollAndCursor();
        return;
    }
    case SELECT_STEP_CLOSE: {
        CounterEntry* entries = g_CounterEntries;
        for (s32 i = 0; i < work->entryCount; i++) {
            CounterEntry& entry = entries[work->entries[i]];
            if (entry.flags & COUNTER_ENTRY_ACTIVE) {
                entry.state = COUNTER_STATE_CLOSE;
                entry.timer = 0;
            }
        }
        if (pouch::g_PouchData->side == 0) {
            u32 mask = 0;
            if (g_StatusWork.flags & STATUS_OPENED) {
                mask = ~0x21fu;
            } else if (g_StatusWork.flags & STATUS_OPENING) {
                mask = ~0x20fu;
            }
            if (mask != 0) {
                g_StatusWork.flags = (mask & g_StatusWork.flags) | STATUS_OPENING | STATUS_OPEN_PENDING;
            }
            if (g_StatusWork.flags & STATUS_CLOSED) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0x2fu) | STATUS_CLOSING | STATUS_CLOSE_PENDING;
            } else if (g_StatusWork.flags & STATUS_CLOSING) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0xfu) | STATUS_CLOSING | STATUS_CLOSE_PENDING;
            }
        }
        g_Manager->m_SelectWindow->close();
        work->step++;
        break;
    }
    case SELECT_STEP_END: {
        if (g_Manager->m_SelectWindow->m_BuildStep != SELECT_BUILD_IDLE) {
            return;
        }
        if (g_CounterEntries[work->titleEntry].flags & COUNTER_ENTRY_ANIMATING) {
            return;
        }
        if (work->entryCount >= 1) {
            CounterEntry* entries = g_CounterEntries;
            entries[work->titleEntry].flags &= ~COUNTER_ENTRY_ACTIVE;
            for (s32 i = 1; i < work->entryCount; i++) {
                entries[work->entries[i]].flags &= ~COUNTER_ENTRY_ACTIVE;
            }
        }
        work->flags |= WORK_DECIDED | WORK_CLOSED;
        work->step++;
        break;
    }
    }
}

/** Does nothing: the window draws itself. */
void SelectDisp() {}

/** Prints the window's title once its entry has come in. */
void SelectHelpMain() {
    s32 entry = g_Manager->m_SelectWindow->m_Work->helpEntry;
    if (g_CounterEntries[entry].flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    std::string title = g_Manager->m_SelectWindow->getTitle();
    g_Manager->m_SelectWindow->printTitle(title.c_str());
}

/** Scrolls the explanation's text with the stick. */
void HelpMain(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    if (entry->text.empty()) {
        entry->lines = 1;
    } else if (entry->lines > 2) {
        u32 stick = pouch::g_PouchData->stickTrigger;
        if (stick & WIN_KEY_SUBSTICK_UP) {
            entry->scroll -= 2;
            if (entry->scroll < 0) {
                entry->scroll = 0;
            }
        } else if (stick & WIN_KEY_SUBSTICK_DOWN) {
            if ((entry->lines + 1) / 2 - 1 > (entry->scroll + 1) / 2) {
                entry->scroll += 2;
            }
        }
    }
}

/** Explains the item under the cursor. */
void SetSelectItemHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const wld::fld::item::ItemData* item =
        wld::fld::data::GetItemData(static_cast<u16>(work->items[work->cursor].itemId));
    if (item->contentsLabel == nullptr) {
        return;
    }
    entry->text = std::string(item->contentsLabel);
    s32 kind = work->getKindIndex();
    // The windows that give a badge show the hands.
    bool showsHands;
    switch (kind) {
        case WINMGR_SELECT_SHOP_RECEIVE:
        case WINMGR_SELECT_MODE_BADGEBUY:
        case WINMGR_SELECT_MODE_BADGECHANGE:
        case WINMGR_SELECT_MODE_BOTTAKURUCHANGE:
        case WINMGR_SELECT_MODE_BOTTAKURU100:
        case WINMGR_SELECT_MODE_BOTTAKURU_WIN:
        case WINMGR_SELECT_MODE_BOTTAKURU_DOU:
        case WINMGR_SELECT_MODE_BTERESACHANGE:
            showsHands = true;
            break;
        default:
            showsHands = false;
            break;
    }
    Explain* explain = g_Manager->m_Explain;
    if (explain != nullptr && !explain->m_HeldByMenu) {
        explain->m_NeedBp = item->kind - static_cast<u32>(wld::fld::item::ITEM_KIND_BADGE_JUMP) <
                                      wld::fld::item::ITEM_KIND_BADGE_OTHER - wld::fld::item::ITEM_KIND_BADGE_JUMP + 1
                                  ? item->needBp : -1;
        explain->m_ShowHands = showsHands;
        explain->m_ShowShine = false;
        explain->setTexts(item, item->contentsLabel, "", "");
        explain->updateTexts();
    }
}

/** Plays the decision sound of the window's kind. */
void PlaySelectDecideSE() {
    s32 kind = GetSelectWork()->getKindIndex();
    switch (kind) {
        default:
            snd::se::Play("", "SE_SYS_Decide_Small", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case WINMGR_SELECT_KEYITEM:
        case WINMGR_SELECT_ITEM:
        case WINMGR_SELECT_SHOP_LEAVE:
        case WINMGR_SELECT_SHOP_RECEIVE:
        case WINMGR_SELECT_MODE_LUIGI:
        case WINMGR_SELECT_MODE_JOHOYAKETI:
        case WINMGR_SELECT_MODE_QUEST:
        case WINMGR_SELECT_MODE_ACMASTER:
            snd::se::Play("", "SE_SYS_Decide_Middle", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
    }
}

/** Does nothing: the list's own frame runs the window. */
void SelectPartyMain(CounterEntry* entry) {}

/** Explains the partner under the cursor when a partner's rank changes. */
void SelectPartyHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const char* help = (work->items[work->cursor].flags & ITEM_DISABLED) ? "helperr" : "help";
    const char* rank = "lankdown";
    if (work->kind.type == SELECT_VALUE_INT || work->kind.type == SELECT_VALUE_FLOAT ||
        work->kind.type == SELECT_VALUE_STRING) {
        s32 kind = work->getKindIndex();
        rank = kind - static_cast<u32>(WINMGR_SELECT_MODE_PARTYSELECT) <= 1 ? "lankup" : "lankdown";
    }
    static const u16 s_PartnerIds[] = {pouch::PARTY_CHRISTINE, pouch::PARTY_NOKOTARO, pouch::PARTY_CLOUD,
                                       pouch::PARTY_YOSHI,     pouch::PARTY_VIVIAN,   pouch::PARTY_BARREL,
                                       pouch::PARTY_CHUCHULINA};
    static const char* const s_PartnerSuffixes[] = {"_kur", "_nok", "_win", "_yos", "_viv", "_bom", "_chu"};
    pouch::PouchData* pouch = g_PouchData;
    u16 id = static_cast<u16>(work->items[work->cursor].itemId);
    u16 partnerId = s_PartnerIds[id];
    s32 lv = pouch->party[partnerId].lv + 1;
    char text[0x40];
    sprintf(text, "%s_%s_lank%d%s", help, rank, lv, s_PartnerSuffixes[id]);
    entry->text = std::string(text);
    if (work->getKindIndex() == WINMGR_SELECT_MODE_PARTYSELECT) {
        Explain* explain = g_Manager->m_Explain;
        if (explain != nullptr) {
            s32 cursor = work->cursor;
            const char* body = entry->text.c_str();
            bool showShine = !(work->items[cursor].flags & ITEM_GRAY);
            explain->m_NeedBp = -1;
            explain->m_ShowHands = false;
            explain->m_ShowShine = showShine;
            explain->setTexts(nullptr, body, "", "");
            explain->updateTexts();
        }
        return;
    }
    HelpDraw(entry);
}

/** Does nothing: the list's own frame runs the window. */
void SelectMarioMain(CounterEntry* entry) {}

/** Explains the stat under the cursor when Mario's level changes. */
void SelectMarioHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const SelectWork::Item& row = work->items[work->cursor];
    const char* help = (row.flags & ITEM_DISABLED) ? ((row.flags & ITEM_STAT_MAX) ? "helperr2" : "helperr") : "help";
    const char* fmt = work->getKindIndex() == WINMGR_SELECT_MODE_MARIOLEVELUP ? "%s_levelup%s" : "%s_leveldown%s";
    static const char* const s_MarioSuffixes[] = {"_hp", "_fp", "_bp"};
    char text[0x40];
    sprintf(text, fmt, help, s_MarioSuffixes[static_cast<u16>(row.itemId)]);
    entry->text = std::string(text);
    HelpDraw(entry);
}

/** Prints the title of the window's kind. */
void SelectTitleDisp() {
    SelectWork* work = GetSelectWork();
    s32 entry = work->titleEntry;
    if (g_CounterEntries[entry].flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    const char* title;
    switch (work->getKindIndex()) {
    case WINMGR_SELECT_MODE_JOHOYAPERFECT:
        title = "msg_window_title_5";
        break;
    case WINMGR_SELECT_MODE_LUIGI:
    case WINMGR_SELECT_MODE_SEVENWONDERS:
    case WINMGR_SELECT_MODE_MOKORIM:
        title = "msg_window_title_6";
        break;
    default:
        title = "msg_window_title_6";
        break;
    }
    u16 buf[0x400];
    msg::g_Manager->copyLabelText(buf, sizeof(buf), title, false, false, false);
    nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), buf);
    if (work->getKindIndex() == WINMGR_SELECT_MODE_JOHOYAPERFECT) {
        // The identity matrix is asked for twice and not used.
        static_cast<void>(math::Mtx43::Identity());
        static_cast<void>(math::Mtx43::Identity());
    }
    if (work->itemCount > work->getWindowData()->rowCount && (g_PouchData->vCount & 0x1c) <= 0x13) {
        work->getWindowData();
    }
}

/** Takes off the badge worn in place `index`; false when there is none. */
inline bool ClearEquipBadge(pouch::PouchData* data, s32 index) {
    if (data->equipBadges[index] == pouch::ITEM_NULL) {
        return false;
    }
    data->equipBadges[index] = pouch::ITEM_NULL;
    return true;
}

/** Whether badge slot `index` holds a badge. */
inline bool IsEquipBadge(pouch::PouchData* data, s32 index) {
    return data->equipBadges[index] != pouch::ITEM_NULL;
}

/**
 * Sets Mario's base HP and FP and his BP, and fills his HP and FP up. When the badges he wears need more BP, all are
 * taken off; `badgeClear` tells it.
 */
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear) {
    pouch::PouchData* pouch = g_PouchData;
    pouch->maxHpBase = hp;
    pouch->maxFpBase = fp;
    pouch->maxBp = bp;
    pouch->reviseMarioParam();
    pouch->hp = pouch->maxHp;
    pouch->fp = pouch->maxFp;
    if (pouch->unallocatedBp < 0) {
        for (s32 i = 0; i < pouch::BADGE_COUNT;) {
            s32 index = i++;
            if (IsEquipBadge(g_PouchData, index)) {
                ClearEquipBadge(g_PouchData, index);
            }
        }
        g_PouchData->reviseMarioParam();
        *badgeClear = true;
        return;
    }
    *badgeClear = false;
}

MessageWindowManager* g_MessageWindowManager;

/** Asks the window's selector to close and forgets it. */
void MessageWindow::closeSelector() {
    m_Selector->close();
    m_Selector = nullptr;
}

namespace {

/** The message of window `window`, or null. */
inline msg::Message* GetWindowMessage(s32 window) {
    return g_MessageWindowManager->m_Windows[window].m_Message.get();
}

}  // namespace

/**
 * Puts the speaker of the message back in its stay pose: the battle unit's, or the partner or NPC named as
 * the speaker (GameCube msgSetStayPose).
 */
static void SetStayPose(MessageWindowOwner** owner) {
    // FAKE: an empty asm: without it the compiler reads `*owner` at another place than the original.
    FAKE_VALUE(owner);
    MessageWindowOwner* data = *owner;
    if (data->m_Flags & MessageWindowOwner::FLAG_BATTLE_UNIT) {
        wld::btl::unit::ChangeStayPose(data->m_UnitId);
        return;
    }
    if (strlen(data->m_StayPose) == 0) {
        return;
    }
    wld::chr::Chr* chr = wld::fld::party::GetHandle(data->m_SpeakerName, wld::fld::party::PartyHandle()).get();
    if (chr == nullptr) {
        chr = wld::fld::npc::GetHandle(data->m_SpeakerName, wld::fld::npc::NpcHandle()).get();
        if (chr == nullptr) {
            return;
        }
    }
    chr->changeAnime(data->m_StayPose, 0, 0.0f, false, false);
}

/** Gives message window `window` the voice `voice`. */
void SetMessageVoice(s32 window, const char* voice) {
    // FAKE: the FAKE_VALUE of the index below and the branch weight: they put the code in the original's order.
    s64 idx = window;
    MessageWindowManager* manager = g_MessageWindowManager;
    MessageWindow& slot = manager->m_Windows[idx];
    if (manager == nullptr) {
        return;
    }
    if (slot.m_Message.get() == nullptr || __builtin_expect_with_probability(voice == nullptr, 1, 0.6)) {
        return;
    }
    FAKE_VALUE(idx);
    slot.m_Message.get()->setVoice(voice);
    // A voice named, not switched, turns the voice back on.
    std::string name(voice);
    if (!name.empty() && name != "Enable" && name != "Disable") {
        slot.m_Message.get()->m_VoiceDisabled = false;
    }
}

/** Sets the animations that the speaker of message window `window` plays while talking and while waiting. */
void SetMessageTalkPose(s32 window, const char* talk, const char* stay) {
    MessageWindowManager* manager = g_MessageWindowManager;
    MessageWindow& slot = manager->m_Windows[window];
    if (manager == nullptr) {
        return;
    }
    msg::Message* message = slot.m_Message.get();
    if (message == nullptr || slot.m_Owner == nullptr) {
        return;
    }
    MessageWindowOwner* data = *slot.m_Owner;
    strncpy(data->m_TalkPose, talk, sizeof(data->m_TalkPose));
    data->m_TalkPose[sizeof(data->m_TalkPose) - 1] = '\0';
    strncpy(data->m_StayPose, stay, sizeof(data->m_StayPose));
    data->m_StayPose[sizeof(data->m_StayPose) - 1] = '\0';
    slot.m_Message.get()->setChrAnime(talk, stay);
}

/** The windows' frame functions (a message's, a clearing message's, a selection's) and the release. */
static void MessageMain(MessageWindow* window);
static void ClearMain(MessageWindow* window);
static void SelectMain(MessageWindow* window);
static void MessageDelete(MessageWindow* window);

namespace {

/** The milliseconds of `ticks` of the field clock. */
inline u32 TicksToMsec(s64 ticks) {
    nn::os::Tick tick(ticks);
    return static_cast<u32>(nn::os::ConvertToTimeSpan(tick).GetMilliSeconds());
}

/** Whether X counts as a key for the message, like A and B. */
// FAKE: always_inline: otherwise MessageMain, which calls it on a rare path too, keeps it as a function there.
__attribute__((always_inline)) inline bool IsKeyX(MessageWindowOwner** owner) {
    if ((*owner)->m_Flags & MessageWindowOwner::FLAG_KEY_X) {
        return true;
    }
    msg::Handle<msg::Message> handle = (*owner)->m_Window->m_Message;
    msg::Message* message = handle.get();
    return message != nullptr && message->m_KeyX;
}

/** ZL or ZR: goes back to the page before. */
const u32 MESSAGE_KEY_BACK = 0xc000;

/** Goes back a page, if there is one before the one shown. */
inline bool PrevStage(MessageWindowOwner** owner) {
    MessageWindowOwner* work = *owner;
    work->m_Stage--;
    if (work->m_Stage < 0) {
        work->m_Stage = 0;
        return false;
    }
    return true;
}
/** Goes to the next page while paging back, at most to the last. */
inline void NextStage(MessageWindowOwner** owner) {
    MessageWindowOwner* work = *owner;
    s32 stage = work->m_Stage;
    s32 last = work->m_StageCount - 1;
    work->m_Stage = stage >= last ? last : stage + 1;
}

/** Keeps the scroll `scroll` as a page to go back to, unless it is the last one kept. */
inline void PushStage(MessageWindowOwner** owner, s32 scroll) {
    MessageWindowOwner* work = *owner;
    if (work->m_Flags & MessageWindowOwner::FLAG_NO_STAGE) {
        return;
    }
    s32 count = work->m_StageCount;
    if (count < MessageWindowOwner::STAGE_MAX - 1 && (count == 0 || work->m_StageScrolls[count - 1] != scroll)) {
        work->m_StageCount = count + 1;
        work->m_StageScrolls[count] = scroll;
    }
}

// Set once a character's sound has played in this frame.
bool s_ClearMsgSePlayed;

/** Plays the sound of a printed character, once a frame. */
inline void PlayCharSE(MessageWindowOwner** owner) {
    MessageWindowOwner* work = *owner;
    if (work->m_Window->m_Type != MessageWindow::TYPE_SMALL && !s_ClearMsgSePlayed) {
        snd::se::Play("msg", "SFX_MESSAGE1_1", snd::Fade(0.0f), 0.0f, static_cast<f32>(work->m_Volume));
        s_ClearMsgSePlayed = true;
    }
}

}  // namespace

namespace {

/** The renderer's scene called `name`, or null. */
inline gfx::SceneObj* FindScene(const char* name) {
    return dynamic_cast<gfx::SceneObj*>(gfx::g_Manager->m_Renderer->findObj(name));
}

/** The description of a message `label`, everything else empty. */
inline msg::MessageParam MakeMessageParam(const char* label) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label;
    return param;
}

/** Gives `to` the value `from`. */
// FAKE: a function of its own that takes the value by value: the original has a copy of it at each call.
inline void CopyValue(msg::Value& to, msg::Value from) { to = from; }

/** Moves the selector's cells to `pos`. */
inline void SetSelectorPos(Selector* selector, const math::Vec3& pos) {
    selector->m_CellPos = pos;
    for (Selector::Cell* cell : selector->m_Cells) {
        const math::Vec3& p = selector->m_CellPos;
        cell->m_Pos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
    }
}

/**
 * The frames the selector waits: `waitFrame` before it answers, `keyLock` before it can be decided (2 when
 * negative).
 */
inline void SetSelectorKeyWait(Selector* selector, s32 keyLock, s32 waitFrame) {
    selector->m_CellsActive = true;
    selector->m_StateActive = true;
    selector->m_Answered = false;
    selector->m_Decided = true;
    selector->m_DecideWait = keyLock < 0 ? 2 : keyLock;
    selector->m_AnswerWait = waitFrame;
    selector->m_SkipOpenAnim = false;
}

/** Puts the cursor on row `row`, kept inside the list. */
inline void SetSelectorCursorRow(Selector* selector, s32 row) {
    if (!selector->m_Cells.empty()) {
        selector->m_CursorRow = std::min(std::max(row, 0), static_cast<s32>(selector->m_Cells.size()) - 1);
    }
}

/** The list scrolls with more than six rows. */
inline void SetSelectorScrolls(Selector* selector) {
    selector->m_Scrolls = selector->m_RowCount > 6;
}

}  // namespace

/**
 * Opens message `winParam->label` in a new window and returns the window. `label` is only copied and freed;
 * WindowParam::windowType is the window's type.
 */
s32 EntryMessage(const char* label, MessageCallback callback, s16 priority, const msg::pm2::WindowParam* winParam) {
    const char* messageLabel = winParam->label;
    s32 type = winParam->windowType;
    msg::pm2::PrintValues values = winParam->values;

    // BUG: -1, when all ten windows are in use, is not checked: the lines below then write before the table.
    s32 window = EntryMessageWindow(priority);
    MessageWindow& slot = g_MessageWindowManager->m_Windows[window];
    slot.m_Main = MessageMain;
    slot.m_Delete = MessageDelete;
    slot.m_Request = MessageWindow::REQUEST_OPEN;
    slot.m_Type = type;
    slot.m_Flags |= MessageWindow::FLAG_BUSY;

    char* labelCopy = new char[std::strlen(label) + 1];
    std::strcpy(labelCopy, label);

    // The window's work is the first free work block; the map's release frees it.
    s32 no = 0;
    while (wld::g_WorkBlocks[no].ptr != nullptr) {
        no++;
    }
    MessageWindowOwner* work =
        static_cast<MessageWindowOwner*>(mem::g_Manager->Alloc(sizeof(MessageWindowOwner) + 0x10, 0x20, 0));
    wld::g_WorkBlocks[no].ptr = work;
    wld::g_WorkBlocks[no].lifetime = wld::WORK_BLOCK_MAP;
    MessageWindowOwner** owner = reinterpret_cast<MessageWindowOwner**>(&wld::g_WorkBlocks[no].ptr);
    std::memset(work, 0, sizeof(MessageWindowOwner));
    work->m_Window = &slot;
    work->m_Flags = 3;
    work->m_Callback = callback;
    work->m_ContinueTime = pouch::g_PouchData->fieldTime;
    work->m_StartTime = pouch::g_PouchData->fieldTime;
    work->m_PrintSpeed = 0;
    work->m_StageCount = 0;
    work->m_StayPose[0] = '\0';
    work->m_TalkPose[0] = '\0';
    work->m_Volume = 0x7f;
    std::memset(work->reserved_f25c, 0, sizeof(work->reserved_f25c));
    work->reserved_f25c[3] = 25;
    if (slot.m_Type == MessageWindow::TYPE_SMALL) {
        work->m_Flags = MessageWindowOwner::FLAG_NO_STAGE | MessageWindowOwner::FLAG_STARTED | 1;
    }
    delete[] labelCopy;

    slot.m_Owner = owner;
    MessageWindowOwner* opened = *slot.m_Owner;
    opened->m_TailState = 0;
    opened->reserved_f28c = 0;

    s32 windowType = slot.m_Type;
    switch (windowType) {
    case MessageWindow::TYPE_NORMAL:
    case MessageWindow::TYPE_PLATE:
    case MessageWindow::TYPE_SYSTEM:
    case MessageWindow::TYPE_KANBAN:
    case MessageWindow::TYPE_BOSS:
    case MessageWindow::TYPE_DIARY:
    case MessageWindow::TYPE_TEC:
    case MessageWindow::TYPE_MAJO:
    case MessageWindow::TYPE_HOUSOU:
    case MessageWindow::TYPE_CLEAR:
        if (!(slot.m_Flags & MessageWindow::FLAG_WPOS)) {
            slot.m_PosX = -280.0f;
            slot.m_PosY = 225.0f;
            slot.m_Width = 560.0f;
            slot.m_Height = 176.0f;
        }
        break;
    case MessageWindow::TYPE_SMALL:
        slot.m_Priority = priority + 10;
        break;
    case MessageWindow::TYPE_SELECT: {
        // A list of choices.
        slot.m_Main = ClearMain;
        slot.m_PosX = static_cast<f32>(-((*slot.m_Owner)->m_BoxWidth / 2));
        slot.m_PosY = static_cast<f32>((*slot.m_Owner)->m_BoxHeight);
        slot.m_Width = static_cast<f32>((*slot.m_Owner)->m_BoxWidth);
        slot.m_Height = static_cast<f32>((*slot.m_Owner)->m_ChoiceCount * 36 + 40);
        (*slot.m_Owner)->m_Choice = (*slot.m_Owner)->m_FirstChoice;
        opened->m_CursorY = slot.m_PosY - static_cast<f32>(opened->m_Choice * 31 + 58);
        if (messageLabel == nullptr) {
            return window;
        }
        slot.m_Main = SelectMain;
        Manager* manager = g_Manager;
        Selector* selector = new Selector(manager);
        manager->m_Items.push_back(*selector);
        slot.m_Selector = selector;
        u32 choices = 0;
        for (s32 i = 0; i < 8; i++) {
            choices |= winParam->selectable[i] << i;
        }
        slot.m_Selector->setup(messageLabel, &values.values, choices);
        s32 row = winParam->cursorDefault;
        if (row != 0) {
            SetSelectorCursorRow(slot.m_Selector, row);
        }
        if (winParam->cursorDisable != -1) {
            slot.m_Selector->m_DisabledChoice = winParam->cursorDisable;
        }
        if (winParam->cancelPlusMinus) {
            slot.m_Selector->m_CancelPlusMinus = true;
        }
        if (!winParam->closeSE.empty()) {
            Selector* list = slot.m_Selector;
            list->m_CloseSE = winParam->closeSE.c_str();
        }
        slot.m_Selector->setRowCoins(winParam->coins, choices);
        slot.m_Selector->setRowMonte(winParam->monte, choices);
        SetSelectorPos(slot.m_Selector, math::Vec3(slot.m_PosX, slot.m_PosY, 0.0f));
        SetSelectorKeyWait(slot.m_Selector, msg::g_Manager->m_KeyLockFrames, msg::g_Manager->m_DefaultPrintWait);
        SetSelectorScrolls(slot.m_Selector);
        return window;
    }
    }

    if (messageLabel == nullptr) {
        return window;
    }
    msg::MessageParam msgParam = MakeMessageParam(messageLabel);
    if (wld::fld::g_Manager->isBattle()) {
        msgParam.scene = FindScene("btlScene2d");
    } else {
        msgParam.scene = FindScene("fldScene2d");
    }
    const msg::UIStyleData* style = msg::g_Manager->getStyleData(messageLabel);
    if (style != nullptr && std::strcmp(style->name, "tec") == 0) {
        msgParam.scene = FindScene("fade_scene");
    }
    for (s32 i = 0; i < 8; i++) {
        CopyValue(msgParam.values[i], values.values[i]);
    }
    const char* speakerName = opened->m_SpeakerName;
    if (std::strlen(speakerName) != 0) {
        wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(speakerName, wld::fld::npc::NpcHandle());
        wld::fld::party::PartyHandle party =
            wld::fld::party::GetHandle(speakerName, wld::fld::party::PartyHandle());
        if (npc.isValid()) {
            msgParam.speaker = npc;
        } else if (party.isValid()) {
            msgParam.speaker = party;
        }
    }
    msg::Manager* manager = msg::g_Manager;
    msg::Message* message = new msg::Message(manager, msgParam);
    manager->m_Messages.push_back(*message);
    msg::Handle<msg::Message> handle(message);
    msg::Message* found = handle.get();
    const char* voice = msg::g_Manager->getVoice(found->m_Label);
    if (voice != nullptr) {
        found->setVoice(voice);
    }
    handle->m_OpenRequest = true;
    handle->m_WindowIndex = window;
    // FAKE: msg::Handle's operator= is a function of its own (src/script/msg.cpp); here the members are copied.
    static_cast<util::HandleBase&>(slot.m_Message) = handle;
    return window;
}

namespace {

/** Moves a talk window to its tail (what the open animation would be is computed and dropped). */
// FAKE: always_inline: otherwise the FAKE_NEW_BLOCK in it keeps it from being inlined.
__attribute__((always_inline)) inline void UpdateTail(MessageWindow* window) {
    s32 type = window->m_Type;
    switch (type) {
    case MessageWindow::TYPE_NORMAL:
    case MessageWindow::TYPE_SMALL:
    case MessageWindow::TYPE_BOSS:
    case MessageWindow::TYPE_TEC:
    case MessageWindow::TYPE_MAJO:
        break;
    default:
        return;
    }
    if (window->m_TogeStyle == 0) {
        return;
    }
    // Where the tail points, on the GameCube's 608 x 480 screen.
    math::Vec3 pos;
    if (window->m_TogeStyle & MessageWindow::TOGE_STYLE_2D) {
        pos = window->m_TogePos;
    } else {
        ::g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&pos, window->m_TogePos);
        pos.set_x((pos.get_x() * 0.5f + 0.5f) * 608.0f);
        pos.set_y((pos.get_y() * 0.5f + 0.5f) * 480.0f);
        type = window->m_Type;
    }
    const math::Vec3 tail = pos;
    // FAKE: an empty asm: the position is stored before the type is compared.
    FAKE_NEW_BLOCK();
    // FAKE: the two terms of the middle, the other way round in the second case.
    f32 left;
    f32 half;
    switch (type) {
    case MessageWindow::TYPE_NORMAL:
    case MessageWindow::TYPE_BOSS:
    case MessageWindow::TYPE_TEC:
    case MessageWindow::TYPE_MAJO:
        left = window->m_PosX;
        half = window->m_Width * 0.5f;
        break;
    case MessageWindow::TYPE_SMALL:
        half = window->m_Width * 0.5f;
        left = half;
        half = tail.get_x() - half;
        window->m_PosX = half;
        if (window->m_TogeStyle & MessageWindow::TOGE_STYLE_UP) {
            window->m_PosY = tail.get_y() - 80.0f;
        } else {
            window->m_PosY = tail.get_y() + 60.0f;
        }
        break;
    default:
        return;
    }
    // The window grows out of the tail's point; the results are not used.
    f32 startX = tail.get_x();
    IntplValue(startX, left + half, 0, window->m_Alpha, 255, false);
    IntplValue(pos.get_y(), window->m_PosY + window->m_Height * -0.5f, 0, window->m_Alpha, 255, false);
    IntplValue(10.0f, window->m_Width, 0, window->m_Alpha, 255, false);
    IntplValue(10.0f, window->m_Height, 0, window->m_Alpha, 255, false);
}

}  // namespace

/** The frame of a window with a message: runs its text, its callback and its requests. */
static void MessageMain(MessageWindow* window) {
    MessageWindowOwner** owner = window->m_Owner;
    MessageWindowOwner* work = *owner;
    switch (window->m_Request) {
    case MessageWindow::REQUEST_CONTINUE: {
        msg::Handle<msg::Message> message = work->m_Window->m_Message;
        if (message.get() == nullptr) {
            goto finished;
        }
        if (work->m_Flags & MessageWindowOwner::FLAG_STARTED) {
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_START, owner);
            }
            work->m_Flags &= ~MessageWindowOwner::FLAG_STARTED;
        }
        if (work->m_PageState == MessageWindowOwner::PAGE_WAIT) {
            goto keyWait;
        }
        if (work->m_PageState == MessageWindowOwner::PAGE_NEXT) {
            work->m_Page++;
            work->m_PageState = MessageWindowOwner::PAGE_PRINT;
            work->m_PageTurned = 1;
            work->m_PrintTime += 100;
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_AFTER_KEY, owner);
            }
        } else {
            u32 msec = TicksToMsec(g_PouchData->fieldTime - work->m_ContinueTime);
            if (!(work->m_Flags & MessageWindowOwner::FLAG_KEY_LOCK)) {
                u32 trigger = g_PouchData->buttonTrigger;
                if (trigger & (IsKeyX(owner) ? WIN_KEY_A | WIN_KEY_B | WIN_KEY_X : WIN_KEY_A | WIN_KEY_B)) {
                    work->m_Flags |= MessageWindowOwner::FLAG_FAST;
                }
            }
            if ((work->m_Flags & (MessageWindowOwner::FLAG_FAST | MessageWindowOwner::FLAG_SLOW)) ==
                MessageWindowOwner::FLAG_FAST) {
                msec *= 100;
            }
            work->m_PrintTime += msec;
        }
        work->m_ContinueTime = g_PouchData->fieldTime;

        if (message->isTextEnd()) {
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_END, owner);
            }
        finished:
            window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
            SetStayPose(window->m_Owner);
            break;
        }
        if (message->m_State == msg::Message::STATE_IDLE) {
            window->m_Request = MessageWindow::REQUEST_IDLE;
            window->m_Flags &= ~MessageWindow::FLAG_BUSY;
            SetStayPose(window->m_Owner);
            break;
        }
        if (message->isPageKeyWait()) {
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_BEFORE_KEY, owner);
            }
        keyWait:
            window->m_Request = MessageWindow::REQUEST_KEY_WAIT;
            break;
        }
        if (message->isKeyWait()) {
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_BEFORE_KEY, owner);
            }
        }
        if (message->m_VoicePlayed) {
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_CELL, owner);
            }
            MessageWindowOwner* spoken = *owner;
            if (spoken->m_Window->m_Type != MessageWindow::TYPE_SYSTEM) {
                spoken->m_TailState = 15;
            }
        }
        break;
    }
    case MessageWindow::REQUEST_KEY_WAIT: {
        bool held = hid::g_Manager->m_Hold.b;
        u32 trigger = g_PouchData->buttonTrigger;
        if ((trigger & (IsKeyX(owner) ? WIN_KEY_A | WIN_KEY_B | WIN_KEY_X : WIN_KEY_A | WIN_KEY_B)) || held) {
            window->m_Request = MessageWindow::REQUEST_CONTINUE;
            work->m_PageState = MessageWindowOwner::PAGE_NEXT;
            if (((g_PouchData->buttonTrigger & WIN_KEY_B) || held) &&
                !(work->m_Flags & MessageWindowOwner::FLAG_KEY_LOCK)) {
                work->m_Flags |= MessageWindowOwner::FLAG_FAST;
            }
        }
        // The page before is asked for, whether or not the text moves on.
        if (g_PouchData->buttonTrigger & MESSAGE_KEY_BACK) {
            work->m_Stage = work->m_StageCount - 1;
            if (PrevStage(window->m_Owner)) {
                window->m_Request = MessageWindow::REQUEST_SCROLL_BACK;
                window->m_RequestTime = g_PouchData->fieldTime;
                snd::se::Play("msg", "SFX_MESSAGE_Z1", snd::Fade(0.0f), 0.0f, 1.0f);
                work->m_Flags |= MessageWindowOwner::FLAG_BACK;
            }
        }
        break;
    }
    case MessageWindow::REQUEST_OPEN:
        window->m_RequestTime = g_PouchData->fieldTime;
        window->m_Request = MessageWindow::REQUEST_FADE_IN;
        // fallthrough
    case MessageWindow::REQUEST_FADE_IN: {
        window->m_Flags |= MessageWindow::FLAG_BUSY;
        window->m_Alpha = TicksToMsec(g_PouchData->fieldTime - window->m_RequestTime) * 255 / 200;
        if (window->m_Alpha > 255) {
            window->m_Alpha = 255;
            window->m_Request = MessageWindow::REQUEST_CONTINUE;
            work->m_StartTime = g_PouchData->fieldTime;
            work->m_ContinueTime = g_PouchData->fieldTime;
        }
        break;
    }
    case MessageWindow::REQUEST_FORCE_CLOSE: {
        window->m_RequestTime = g_PouchData->fieldTime;
        window->m_Request = MessageWindow::REQUEST_RELEASE;
        msg::Message* message = window->m_Message.get();
        if (message != nullptr) {
            message->close();
            message->m_StopOnFinish = true;
        }
        if (window->m_Selector != nullptr) {
            window->closeSelector();
        }
        break;
    }
    case MessageWindow::REQUEST_RELEASE:
        if (window->m_Message.get() == nullptr && window->m_Selector == nullptr) {
            // Gives the work block back.
            wld::WorkBlock* block = WorkBlockOf(window->m_Owner);
            mem::g_Manager->Free(block->ptr);
            block->ptr = nullptr;
            block->lifetime = wld::WORK_BLOCK_FREE;
            window->m_Flags = 0;
            window->m_Owner = nullptr;
            return;
        }
        break;
    case MessageWindow::REQUEST_SCROLL_BACK: {
        s32 target = work->m_StageScrolls[work->m_Stage];
        if (work->m_Scroll < target) {
            break;
        }
        work->m_Scroll -= static_cast<s32>(
            static_cast<f32>(TicksToMsec(g_PouchData->fieldTime - window->m_RequestTime)) * 0.6f);
        window->m_RequestTime = g_PouchData->fieldTime;
        if (work->m_Scroll <= target) {
            work->m_Scroll = target;
            window->m_Request = MessageWindow::REQUEST_PAGING;
        }
        break;
    }
    case MessageWindow::REQUEST_SCROLL_ON: {
        s32 target = work->m_StageScrolls[work->m_Stage];
        if (work->m_Scroll > target) {
            break;
        }
        work->m_Scroll += static_cast<s32>(
            static_cast<f32>(TicksToMsec(g_PouchData->fieldTime - window->m_RequestTime)) * 0.6f);
        window->m_RequestTime = g_PouchData->fieldTime;
        if (work->m_Scroll >= target) {
            work->m_Scroll = target;
            if (work->m_Stage == work->m_StageCount - 1) {
                window->m_Request = MessageWindow::REQUEST_KEY_WAIT;
                work->m_Flags &= ~MessageWindowOwner::FLAG_BACK;
            } else {
                window->m_Request = MessageWindow::REQUEST_PAGING;
            }
        }
        break;
    }
    case MessageWindow::REQUEST_PAGING: {
        u32 trigger = g_PouchData->buttonTrigger;
        if (trigger & (IsKeyX(owner) ? WIN_KEY_A | WIN_KEY_X : WIN_KEY_A)) {
            window->m_Request = MessageWindow::REQUEST_SCROLL_ON;
            window->m_RequestTime = g_PouchData->fieldTime;
            NextStage(owner);
            snd::se::Play("msg", "SFX_MESSAGE_Z1", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (g_PouchData->buttonTrigger & WIN_KEY_B) {
            window->m_Request = MessageWindow::REQUEST_SCROLL_ON;
            window->m_RequestTime = g_PouchData->fieldTime;
            work->m_Stage = work->m_StageCount - 1;
            snd::se::Play("msg", "SFX_MESSAGE_Z1", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (g_PouchData->buttonTrigger & MESSAGE_KEY_BACK) {
            window->m_Request = MessageWindow::REQUEST_SCROLL_BACK;
            window->m_RequestTime = g_PouchData->fieldTime;
        }
        break;
    }
    }

    UpdateTail(window);
}

/** Closes the message and the selector of a slot that is released. */
static void MessageDelete(MessageWindow* window) {
    if (window->m_Owner == nullptr) {
        return;
    }
    msg::Message* message = window->m_Message.get();
    if (message != nullptr) {
        message->close();
        message->m_StopOnFinish = true;
    }
    if (window->m_Selector != nullptr) {
        window->closeSelector();
    }
}

/** The frame of a window whose text runs from its command list (the "clear" messages). */
static void ClearMain(MessageWindow* window) {
    s_ClearMsgSePlayed = false;

    MessageWindowOwner** owner = window->m_Owner;
    MessageWindowOwner* work = *owner;
    if (work->m_Flags & MessageWindowOwner::FLAG_STARTED) {
        if (work->m_Callback != nullptr) {
            work->m_Callback(MESSAGE_CALLBACK_START, owner);
        }
        work->m_Flags &= ~MessageWindowOwner::FLAG_STARTED;
        PushStage(owner, 0);
    }

    if (work->m_ScrollTarget > work->m_Scroll) {
        work->m_Scroll += static_cast<s32>(
            static_cast<f32>(TicksToMsec(g_PouchData->fieldTime - work->m_ContinueTime)) * 0.36f);
        if (!(work->m_Flags & MessageWindowOwner::FLAG_KEY_LOCK)) {
            u32 trigger = g_PouchData->buttonTrigger;
            if (trigger & (IsKeyX(owner) ? WIN_KEY_A | WIN_KEY_B | WIN_KEY_X : WIN_KEY_A | WIN_KEY_B)) {
                work->m_Flags |= MessageWindowOwner::FLAG_FAST;
            }
        }
        if ((work->m_Flags & (MessageWindowOwner::FLAG_FAST | MessageWindowOwner::FLAG_SLOW)) ==
            MessageWindowOwner::FLAG_FAST) {
            work->m_Scroll += static_cast<s32>(
                static_cast<f32>(TicksToMsec(g_PouchData->fieldTime - work->m_ContinueTime)) * 0.36f);
        }
        if (work->m_ScrollTarget < work->m_Scroll) {
            work->m_Scroll = work->m_ScrollTarget;
        }
        work->m_ContinueTime = g_PouchData->fieldTime;
    } else if (work->m_PageState != MessageWindowOwner::PAGE_WAIT) {
        if (work->m_PageState == MessageWindowOwner::PAGE_NEXT) {
            work->m_Page++;
            work->m_PageState = MessageWindowOwner::PAGE_PRINT;
            work->m_PageTurned = 1;
            snd::se::Play("msg", "SE_SYS_Message_Next", snd::Fade(0.0f), 0.0f, 1.0f);
            work->m_PrintTime += 100;
            if (work->m_Callback != nullptr) {
                work->m_Callback(MESSAGE_CALLBACK_AFTER_KEY, owner);
            }
        } else {
            u32 msec = TicksToMsec(g_PouchData->fieldTime - work->m_ContinueTime);
            if (!(work->m_Flags & MessageWindowOwner::FLAG_KEY_LOCK)) {
                u32 trigger = g_PouchData->buttonTrigger;
                if (trigger & (IsKeyX(owner) ? WIN_KEY_A | WIN_KEY_B | WIN_KEY_X : WIN_KEY_A | WIN_KEY_B)) {
                    work->m_Flags |= MessageWindowOwner::FLAG_FAST;
                }
            }
            if ((work->m_Flags & (MessageWindowOwner::FLAG_FAST | MessageWindowOwner::FLAG_SLOW)) ==
                MessageWindowOwner::FLAG_FAST) {
                msec *= 100;
            }
            work->m_PrintTime += msec;
        }
        work->m_ContinueTime = g_PouchData->fieldTime;

        s32 no = work->m_CommandNo;
        const MessageCommand* command = &work->m_Commands[no];
        for (; no < MessageWindowOwner::COMMAND_MAX; no++, command++) {
            if (command->m_Time > static_cast<u32>(work->m_PrintTime)) {
                break;
            }
            switch (command->m_Type) {
            case MessageCommand::TYPE_SKIP_FFF2:
            case MessageCommand::TYPE_SKIP_FFF3:
            case MessageCommand::TYPE_SKIP_FFF4:
            case MessageCommand::TYPE_SKIP_FFF8:
                continue;
            case MessageCommand::TYPE_KEY_LOCK:
                if (command->m_Value != 0) {
                    work->m_Flags = (work->m_Flags & ~MessageWindowOwner::FLAG_FAST) | MessageWindowOwner::FLAG_KEY_LOCK;
                    work->m_PrintTime = command->m_Time;
                } else {
                    work->m_Flags &= ~MessageWindowOwner::FLAG_KEY_LOCK;
                }
                continue;
            case MessageCommand::TYPE_SPEED:
                work->m_PrintSpeed = command->m_Value;
                continue;
            case MessageCommand::TYPE_VOLUME:
                work->m_Volume = command->m_Value;
                continue;
            case MessageCommand::TYPE_CALLBACK:
                if (work->m_Callback != nullptr) {
                    work->m_Callback(MESSAGE_CALLBACK_LINE_FEED, owner);
                }
                continue;
            case MessageCommand::TYPE_STOP:
                // The next frame goes on after it.
                work->m_CommandNo = no + 1;
                work->m_PrintTime = command->m_Time;
                work->m_Flags &= ~MessageWindowOwner::FLAG_FAST;
                goto request;
            case MessageCommand::TYPE_SCROLL:
                work->m_ScrollTarget -= command->m_Scroll;
                work->m_PrintTime = command->m_Time;
                PushStage(owner, work->m_ScrollTarget);
                continue;
            case MessageCommand::TYPE_KEY_WAIT:
                if (command->m_Page == work->m_Page) {
                    work->m_PageState = MessageWindowOwner::PAGE_WAIT;
                    work->m_PrintTime = command->m_Time;
                    work->m_Flags &= ~MessageWindowOwner::FLAG_FAST;
                    if (work->m_Callback != nullptr) {
                        work->m_Callback(MESSAGE_CALLBACK_BEFORE_KEY, owner);
                    }
                }
                continue;
            case MessageCommand::TYPE_END:
                if (work->m_Callback != nullptr) {
                    work->m_Callback(MESSAGE_CALLBACK_END, owner);
                }
                goto commandsDone;
            case MessageCommand::TYPE_CHAR_FFF6:
            case MessageCommand::TYPE_CHAR_FFF7:
            default:
                if (work->m_Callback != nullptr) {
                    work->m_Callback(MESSAGE_CALLBACK_CELL, owner);
                }
                if (command->m_Value & MessageCommand::VALUE_SPOKEN) {
                    PlayCharSE(owner);
                } else if (command->m_Value & MessageCommand::VALUE_SPOKEN_TAIL) {
                    MessageWindowOwner* spoken = *owner;
                    if (spoken->m_Window->m_Type != MessageWindow::TYPE_SYSTEM) {
                        spoken->m_TailState = 15;
                    }
                    PlayCharSE(owner);
                }
                continue;
            }
        }
    commandsDone:
        work->m_CommandNo = no;
    }

request:
    switch (window->m_Request) {
    case MessageWindow::REQUEST_CONTINUE: {
        s8 last = work->m_Choice;
        const pouch::PouchData* pouch = g_PouchData;
        if ((pouch->buttonTrigger & WIN_KEY_PAD_UP) || (pouch->stickTrigger & WIN_KEY_STICK_UP) ||
            (((pouch->buttonRepeat[0] & WIN_KEY_PAD_UP) || (pouch->stickRepeat[0] & WIN_KEY_STICK_UP)) &&
             work->m_Choice != 0)) {
            work->m_Choice--;
        }
        if ((pouch->buttonTrigger & WIN_KEY_PAD_DOWN) || (pouch->stickTrigger & WIN_KEY_STICK_DOWN) ||
            (((pouch->buttonRepeat[0] & WIN_KEY_PAD_DOWN) || (pouch->stickRepeat[0] & WIN_KEY_STICK_DOWN)) &&
             work->m_Choice < work->m_ChoiceCount - 1)) {
            work->m_Choice++;
        }
        if (work->m_Choice < 0) {
            work->m_Choice = work->m_ChoiceCount - 1;
        }
        if (work->m_Choice >= work->m_ChoiceCount) {
            work->m_Choice = 0;
        }
        if (last != work->m_Choice) {
            snd::se::Play("msg", "SFX_CURSOR_MOVE1", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        u32 trigger = g_PouchData->buttonTrigger;
        if (trigger & WIN_KEY_B) {
            switch (work->m_CancelChoice) {
            case -1:
                break;
            case -2:
                work->m_Choice = -1;
                window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
                snd::se::Play("msg", "SFX_CURSOR_CANCEL1", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            default:
                work->m_Choice = work->m_CancelChoice;
                window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
                snd::se::Play("msg", "SFX_CURSOR_CANCEL1", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
        } else if (trigger & WIN_KEY_A) {
            window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
            snd::se::Play("msg", "SFX_CURSOR_OK1", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        break;
    }
    case MessageWindow::REQUEST_CLOSED:
        return;
    case MessageWindow::REQUEST_OPEN:
        window->m_Alpha += 25;
        if (window->m_Alpha >= 256) {
            window->m_Alpha = 255;
            window->m_Request = MessageWindow::REQUEST_CONTINUE;
        }
        break;
    case MessageWindow::REQUEST_FORCE_CLOSE:
        if (window->m_Alpha == 0) {
            window->m_Request = MessageWindow::REQUEST_CLOSED;
            window->m_Flags &= ~MessageWindow::FLAG_BUSY;
            return;
        }
        window->m_Alpha -= 25;
        if (window->m_Alpha < 0) {
            window->m_Alpha = 0;
        }
        break;
    }

    // The cursor follows the choice.
    MessageWindowOwner* cursor = *window->m_Owner;
    f32 targetY = window->m_PosY - static_cast<f32>(cursor->m_Choice * 31 + 58);
    cursor->m_CursorY += (targetY - cursor->m_CursorY) * 0.3f;
}

/** The frame of a window with a selector: done once the selector has closed. */
static void SelectMain(MessageWindow* window) {
    if (window->m_Request == MessageWindow::REQUEST_CLOSED) {
        return;
    }
    if (window->m_Selector == nullptr || window->m_Selector->m_State == Selector::STATE_CLOSED) {
        window->m_Request = MessageWindow::REQUEST_CLOSED;
        window->m_Flags &= ~MessageWindow::FLAG_BUSY;
    }
}

/** Adds the text of `param` to the message of window `window`; `reserved` is not read. */
void AddMessage(const void* reserved, s32 window, const void* param) {
    (void)reserved;
    MessageWindowManager* manager = g_MessageWindowManager;
    // The slot's address is computed before the manager is tested.
    MessageWindow& slot = manager->m_Windows[window];
    if (manager == nullptr || slot.m_Owner == nullptr) {
        return;
    }
    (*slot.m_Owner)->m_ContinueTime = pouch::g_PouchData->fieldTime;
    slot.m_Request = MessageWindow::REQUEST_CONTINUE;
    slot.m_Flags |= MessageWindow::FLAG_BUSY;
    const msg::pm2::WindowParam* winParam = static_cast<const msg::pm2::WindowParam*>(param);
    if (winParam->label != nullptr) {
        msg::MessageParam msgParam = {};
        msgParam.clipScroll = true;
        msgParam.label = winParam->label;
        // Each value goes through a copy.
        for (s32 i = 0; i < 8; i++) {
            msg::Value value(winParam->values.values[i]);
            msgParam.values[i] = value;
        }
        // The message, through a copy of the window's handle.
        msg::Handle<msg::Message> handle = slot.m_Message;
        handle->addText(msgParam);
    }
}

/** Lets the message of window `window` print on. */
void ContinueMessage(s32 window) {
    MessageWindowManager* manager = g_MessageWindowManager;
    // The slot's address is computed before the manager is tested.
    MessageWindow* slot = &manager->m_Windows[window];
    if (manager == nullptr || slot->m_Owner == nullptr) {
        return;
    }
    slot->m_Request = MessageWindow::REQUEST_CONTINUE;
    slot->m_Flags |= MessageWindow::FLAG_BUSY;
    (*slot->m_Owner)->m_ContinueTime = pouch::g_PouchData->fieldTime;
    msg::Message* message = slot->m_Message.get();
    if (message != nullptr && message->m_State == msg::Message::STATE_IDLE) {
        message->m_State = msg::Message::STATE_PRINT;
    }
}

/** Asks window `window` to close when it shows a message. */
void ForceCloseMessage(s32 window) {
    if (g_MessageWindowManager == nullptr) {
        return;
    }
    MessageWindow& slot = g_MessageWindowManager->m_Windows[window];
    if ((slot.m_Flags & MessageWindow::FLAG_OPEN) && slot.m_Request != MessageWindow::REQUEST_NONE &&
        slot.m_Owner != nullptr && (*slot.m_Owner)->m_Label != nullptr) {
        slot.m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
    }
}

/** Closes the open windows showing message `msg`, and tells whether none shows it any more. */
void CloseMessage(const char* msg) {
    MessageWindow* slot = g_MessageWindowManager->m_Windows;
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++, slot = &g_MessageWindowManager->m_Windows[i]) {
        if (slot == nullptr || slot->m_Flags == 0 || slot->m_Request == MessageWindow::REQUEST_NONE) {
            continue;
        }
        MessageWindowOwner** owner = slot->m_Owner;
        if (owner == nullptr || (*owner)->m_Label == nullptr || strcmp((*owner)->m_Label, msg) != 0) {
            continue;
        }
        slot->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
        SetStayPose(owner);
    }
}

/** Whether no open window shows message `msg`. */
bool IsMessageClosed(const char* msg) {
    for (MessageWindow& slot : g_MessageWindowManager->m_Windows) {
        if (&slot == nullptr || slot.m_Flags == 0 || slot.m_Request == MessageWindow::REQUEST_NONE) {
            continue;
        }
        MessageWindowOwner** owner = slot.m_Owner;
        if (owner != nullptr && (*owner)->m_Label != nullptr && strcmp((*owner)->m_Label, msg) == 0) {
            return false;
        }
    }
    return true;
}

/** Makes the message windows, freeing the old ones: InitMessageWindows, which another function repeats. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void InitMessageWindowsImpl() {
    MessageWindowManager* manager =
        static_cast<MessageWindowManager*>(mem::g_Manager->Alloc(sizeof(MessageWindowManager), 0x10, 0));
    g_MessageWindowManager = manager;
    for (MessageWindow& window : manager->m_Windows) {
        window.m_Flags = 0;
        window.m_Owner = nullptr;
        window.m_Selector = nullptr;
        window.m_Message.reset();
    }
}

/** Makes the message windows. */
void InitMessageWindows() {
    InitMessageWindowsImpl();
}

/** Releases every window's work and empties the windows. */
void ReInitMessageWindows() {
    if (g_MessageWindowManager == nullptr) {
        InitMessageWindowsImpl();
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (MessageWindow& window : g_MessageWindowManager->m_Windows) {
        // What MessageWindow::clearAll does, written out, with both handles reset member by member.
        window.m_Request = MessageWindow::REQUEST_NONE;
        window.m_Flags = 0;
        window.m_Priority = 0;
        window.m_Alpha = 0;
        window.m_Type = MessageWindow::TYPE_NORMAL;
        window.m_PosX = 0.0f;
        window.m_PosY = 0.0f;
        window.m_Width = 0.0f;
        window.m_Height = 0.0f;
        window.m_RequestTime = 0;
        window.m_Owner = nullptr;
        window.m_TogeStyle = 0;
        window.m_TogePos = math::Vec3(0.0f, 0.0f, 0.0f);
        window.m_Main = nullptr;
        window.m_Delete = nullptr;
        window.m_Message.reset();
        window.m_Speaker.reset();
        if (window.m_Selector != nullptr) {
            window.closeSelector();
        }
        window.m_Flags = 0;
        window.m_Owner = nullptr;
        window.m_Selector = nullptr;
    }
}

/** Takes a free window for a message of `priority`, -1 when none is free. */
s32 EntryMessageWindow(s16 priority) {
    MessageWindow* window = g_MessageWindowManager->m_Windows;
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++, window++) {
        if (window->m_Flags & MessageWindow::FLAG_OPEN) {
            continue;
        }
        window->clearAll();
        window->m_Priority = priority;
        window->m_Flags = MessageWindow::FLAG_OPEN;
        return i;
    }
    return -1;
}

/** Runs the open windows for a frame. */
void UpdateMessageWindows() {
    MessageWindowManager* manager = g_MessageWindowManager;
    for (MessageWindow& window : manager->m_Windows) {
        if ((window.m_Flags & MessageWindow::FLAG_OPEN) && window.m_Main != nullptr) {
            window.m_Main(&window);
        }
    }
}

/** The message window whose speaker is called `speaker`, or -1. */
s32 FindMessageWindow(const char* speaker) {
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++) {
        MessageWindow& window = g_MessageWindowManager->m_Windows[i];
        if (!(window.m_Flags & MessageWindow::FLAG_OPEN) || window.m_Owner == nullptr) {
            continue;
        }
        MessageWindowOwner* data = *window.m_Owner;
        if (data != nullptr && strcmp(data->m_SpeakerName, speaker) == 0) {
            return i;
        }
    }
    return -1;
}

Selector::Cell::Cell(Selector* selector)
    : m_Node(nullptr),
      m_Index(-1),
      m_Pos(),
      m_Selected(0),
      reserved_81(),
      m_Enabled(true),
      reserved_84(true),
      m_CanX(false),
      m_State(0) {
    // Assigned in the body, not in the initialiser list: addRow stores it last.
    m_Selector = selector;
}

/** Takes the cell's node off the scene. */
Selector::Cell::~Cell() {
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
}

Selector::Selector(Manager* manager)
    : Item(manager),
      m_State(0),
      m_Wait(0),
      m_ColumnRows(0),
      m_ColumnStep(0),
      m_RowStep(0),
      reserved_6d4(0),
      m_CellsActive(false),
      m_StateActive(false),
      m_Decided(false),
      m_Opened(false),
      m_Answered(false),
      m_CancelRow(-1),
      m_Cursor(0),
      reserved_700(1),
      m_Scrolls(true),
      m_ShowsExplain(false),
      m_SkipOpenAnim(false),
      m_Choices(0xffffffffu),
      m_RowCount(0),
      m_CursorRow(0),
      m_DecideWait(0),
      m_AnswerWait(0),
      m_SelectAnimRequested(false),
      m_CancelPlusMinus(false),
      m_CloseSE(""),
      m_DecideSE(""),
      m_CancelSE(""),
      m_Node(nullptr) {
    m_ColumnRows = 999;
    m_ColumnStep = 500;
    m_RowStep = 90;
    reserved_6d4 = 0;
    m_Node = g_SceneNodes->addNode("Selector");
    m_Layer.setup("Wdw_Select_Talk", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_CursorFinger.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.attach("Lct_IO", &m_Layer, math::Vec3());
}

Selector::~Selector() {
    m_Window.finalize();
    m_Layer.finalize();
    m_CursorFinger.finalize();
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
    for (Cell* cell : m_Cells) {
        delete cell;
    }
    m_Cells.clear();
}

/** Nothing to wait for: update builds the layouts. */
bool Selector::prepare() { return true; }

/** Whether the animation of button `row` has ended. */
bool Selector::isButtonAnimEnd(s32 row) {
    std::string lct = std::string("Lct_Btn") + std::to_string(row + 1);
    return m_Layer.isPartAnimEnd(lct.c_str(), 0);
}

/** Plays animation `anim` on button `row`, its Disable form for a choice that is not offered. */
void Selector::playButtonAnim(s32 row, const char* anim, s32 channel) {
    std::string lct = std::string("Lct_Btn") + std::to_string(row + 1);
    const char* name = anim;
    // The disabled choice plays the Disable variants.
    if (m_DisabledChoice == getRowChoice(row)) {
        if (strcmp(anim, "Btn_Select_Talk_Select") == 0) {
            name = "Btn_Select_Talk_DisableSelect";
        } else if (strcmp(anim, "Btn_Select_Talk_Default") == 0) {
            name = "Btn_Select_Talk_Disable";
        } else if (strcmp(anim, "Btn_Select_Talk_Push") == 0) {
            name = "Btn_Select_Talk_DisablePush";
        }
    }
    m_Layer.playPartAnim(lct.c_str(), name, channel, true, false, false);
}

/** The size of the buttons, "S", "M" or "L", by the widest row and the label's style. */
std::string Selector::getButtonSize() {
    UI* ui = m_Layer.findUI("Lct_Btn1", "Txt_");
    s32 width = 0;
    bool wide = false;
    if (ui != nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
        for (s32 i = 0; i < m_RowCount; i++) {
            const Row& row = m_Rows[i];
            msg::SetTextStyle(writer, m_Label.c_str());
            nn::font::Rectangle rect = {};
            writer->CalcStringRect(&rect, msg::AsU16(row.m_Text), row.m_Length);
            s32 rowWidth = static_cast<s32>(rect.right - rect.left);
            // The row that B picks shows the button.
            if (i == m_CancelRow) {
                rowWidth += 50;
            }
            if (row.m_Coins > 0 || row.m_Monte > 0) {
                const char* style = msg::g_Manager->getStyleData(m_Label.c_str())->name;
                if (strcmp(style, "select_s") == 0 || strcmp(style, "select_ex") == 0) {
                    rowWidth += 130;
                } else if (strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_m") == 0) {
                    rowWidth += 130;
                } else if (strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_l") == 0) {
                    rowWidth += 160;
                }
                if (row.m_Coins > 99 || row.m_Monte > 99) {
                    wide = true;
                }
            }
            width = width < rowWidth ? rowWidth : width;
        }
    }
    // A large style that fits in a medium button takes the medium one.
    const char* style = msg::g_Manager->getStyleData(m_Label.c_str())->name;
    bool medium;
    if (strcmp(style, "select_l") == 0) {
        if (width <= 480) {
            medium = true;
        } else {
            return "L";
        }
    } else {
        medium = strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_m") == 0;
    }
    if ((width > 320 || wide) && medium) {
        return "M";
    }
    return "S";
}

namespace {

/**
 * Prints the first `length` characters of `text` with a copy of `writer` and moves the writer's cursor behind
 * them.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PrintTextWriter(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** Prints the number `value` on the text locator `ui` of a button, in the style of the buttons' numbers. */
void SetButtonNumber(UI* ui, s32 value) {
    char16_t text[0x80];
    msg::pm2::InsertValues values;
    values.values[0] = value;
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), "Btn_Select_Talk_00");
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->m_Pane->m_NarrowStyle = true;
    writer->StartPrint();
    writer->resetCursor();
    msg::SetTextStyle(writer, "Btn_Select_Talk_00");
    PrintTextWriter(writer, text, length);
    writer->EndPrint();
}

}  // namespace

/** Gives button `row` (on locator `parent`) of an exchange selection its Monte and coins. */
// FAKE: this function and the next are not static: the compiler then inlines them late, as in the original.
void SetupExchangeRow(Selector* selector, s32 row, std::string parent) {
    selector->playButtonAnim(row, "Btn_Select_Talk_View_Exchange", 3);
    s32 coins = selector->m_Rows[row].m_Coins;
    s32 monte = selector->m_Rows[row].m_Monte;
    if (UI* monteUI = selector->m_Layer.findUI(parent.c_str(), "Txt_Monte")) {
        SetButtonNumber(monteUI, monte);
    }
    if (UI* coinUI = selector->m_Layer.findUI(parent.c_str(), "Txt_Coin")) {
        SetButtonNumber(coinUI, coins);
    }
}

/** Prints the text of button `row` (on locator `parent`), and its cost if it has one. */
void SetupTextRow(Selector* selector, s32 row, std::string parent) {
    bool hasCost = selector->m_Rows[row].m_Coins > 0 || selector->m_Rows[row].m_Monte > 0;
    std::string size = selector->getButtonSize();
    const char* txtNode;
    if (size == "L") {
        txtNode = hasCost ? "Txt_L_Coin" : (selector->m_CancelRow == row ? "Txt_L_Key" : "Txt_L");
    } else if (size == "M") {
        txtNode = hasCost ? "Txt_M_Coin" : "Txt_M";
    } else {
        txtNode = hasCost ? "Txt_S_Coin" : "Txt_";
    }
    if (UI* txtUI = selector->m_Layer.findUI(parent.c_str(), txtNode)) {
        msg::TextWriter* writer = txtUI->m_TextPane.get()->m_Writer.get();
        writer->m_Pane->m_NarrowStyle = true;
        writer->StartPrint();
        writer->resetCursor();
        msg::SetTextStyle(writer, selector->m_Label.c_str());
        PrintTextWriter(writer, selector->m_Rows[row].m_Text, selector->m_Rows[row].m_Length);
        writer->EndPrint();
    }
    s32 cost = selector->m_Rows[row].m_Coins > 0 ? selector->m_Rows[row].m_Coins : selector->m_Rows[row].m_Monte;
    if (cost > 0) {
        if (UI* costUI = selector->m_Layer.findUI(parent.c_str(), "Txt_2_")) {
            char16_t text[0x80];
            msg::pm2::InsertValues values;
            values.values[0] = cost;
            s32 length = msg::pm2::ExpandText(values, text, sizeof(text), "Btn_Select_Talk_00");
            msg::TextWriter* writer = costUI->m_TextPane.get()->m_Writer.get();
            writer->m_Pane->m_NarrowStyle = true;
            writer->StartPrint();
            writer->resetCursor();
            msg::SetTextStyle(writer, "Btn_Select_Talk_00");
            PrintTextWriter(writer, text, length);
            writer->EndPrint();
        }
    }
}

/** Whether `cell` takes the cursor. */
inline bool IsCellActive(const Selector::Cell* cell) {
    return cell->m_Selector->m_CellsActive & cell->m_Enabled;
}

/** One frame of the selector: opening, choosing, closing. */
void Selector::update() {
    if (m_Window.m_Parts.empty() && m_Window.isLoaded()) {
        m_Window.build();
    }
    if (m_Layer.m_Parts.empty() && m_Layer.isLoaded()) {
        m_Layer.build();
        m_Layer.hideOutOfLine();
    }
    if (m_CursorFinger.m_Parts.empty() && m_CursorFinger.isLoaded()) {
        m_CursorFinger.build();
        m_CursorFinger.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        m_CursorFinger.hideOutOfLine();
    }

    // The selector opens once every layer is built.
    if (m_Decided && !m_Opened) {
        if (m_Layer.m_Parts.empty() || m_CursorFinger.m_Parts.empty() || m_Window.m_Parts.empty()) {
            goto decided;
        }
        std::string anim = [this] { return "Wdw_Select_Talk_Type_" + getButtonSize(); }() + std::to_string(m_RowCount);
        if (!m_Layer.m_Model->m_Obj->m_AnimSet->hasAnime(anim.c_str())) {
            anim = "Wdw_Select_Talk_Type_L6";
        }
        m_Layer.playAnim(anim.c_str(), 0, false, false, false);
        m_Layer.show();
        if (m_Window.m_Model != nullptr) {
            m_Window.m_Model->m_Translate = vaddq_f32(
                m_CellPos._v,
                math::Vec3(0.0f, static_cast<f32>(m_RowCount * -24 - 42), 20.0f)._v);
        }
        m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
        if (m_SkipOpenAnim && !m_Window.m_Parts.empty()) {
            gfx::ModelAnim* winAnim = m_Window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (winAnim != nullptr && winAnim->m_FrameCtrl != nullptr) {
                winAnim->setFrame(winAnim->m_FrameCtrl->m_EndFrame);
            }
        }
        for (s32 i = 0; i < m_RowCount; ++i) {
            std::string btnName = std::string("Lct_Btn") + std::to_string(i + 1);
            BindModel* btnModel = m_Layer.findPartModel(btnName.c_str());
            if (btnModel == nullptr) {
                continue;
            }
            playButtonAnim(i, (m_DecideWait < 1 && i == m_CursorRow)
                                  ? "Btn_Select_Talk_Select"
                                  : "Btn_Select_Talk_Default",
                           0);
            const char* viewAnim = m_Rows[i].m_Coins > 0
                                       ? "Btn_Select_Talk_View_Coin"
                                       : (m_Rows[i].m_Monte > 0 ? "Btn_Select_Talk_View_Monte"
                                                                : "Btn_Select_Talk_View_Default");
            if (i == m_CancelRow) {
                viewAnim = "Btn_Select_Talk_View_B";
            }
            playButtonAnim(i, viewAnim, 1);
            std::string sizeAnim = "Btn_Select_Talk_Size_" + getButtonSize();
            playButtonAnim(i, sizeAnim.c_str(), 2);
            if (i < m_RowCount) {
                if (strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_ex") == 0 &&
                    i != m_CancelRow) {
                    SetupExchangeRow(this, i, btnName);
                } else {
                    SetupTextRow(this, i, btnName);
                }
            } else {
                btnModel->m_Visible = false;
            }
        }
        m_Opened = true;
    }
    m_Window.update();
    m_CursorFinger.update();
    if (!m_Decided) {
        return;
    }
decided:
    if (m_DecideWait - 1 >= 0) {
        if (--m_DecideWait != 0) {
            return;
        }
        m_SelectAnimRequested = true;
    }
    s32 x = 0;
    s32 y = 0;
    if (m_Scrolls) {
        s32 col = m_CursorRow / m_ColumnRows;
        s32 row = m_CursorRow % m_ColumnRows;
        x = col * -m_ColumnStep;
        y = row > 3 ? m_RowStep * (row - 3) : 0;
    }
    s32 index = 0;
    s32 c = 0;
    s32 r = 0;
    for (Cell*& cell : m_Cells) {
        s32 px = x + c * m_ColumnStep;
        s32 py = y - m_RowStep * r;
        cell->m_Pos = m_CellPos + math::Vec3(static_cast<f32>(px), static_cast<f32>(py), 0.0f);
        cell->m_Selected = (index == m_CursorRow);
        if (++r >= m_ColumnRows) {
            r = 0;
            c++;
        }
        index++;
    }
    for (Cell* cell : m_Cells) {
        s32& cellState = cell->m_State;
        Selector* parent = cell->m_Selector;
        u8 ready = parent->m_CellsActive;
        u8 enabled = cell->m_Enabled;
        s32 state = parent->m_State;
        u8 showsExplain = parent->m_ShowsExplain;
        u8 active = enabled & ready;
        u8 selected = cell->m_Selected;
        if (showsExplain && state != Selector::STATE_CLOSED && selected && active) {
            if (!cell->m_Texts[1].empty()) {
                Explain* explain = ui::g_Manager->m_Explain;
                if (explain != nullptr) {
                    const char* text = cell->m_Texts[1].c_str();
                    explain->m_NeedBp = -1;
                    explain->m_ShowHands = false;
                    explain->m_ShowShine = false;
                    explain->setTexts(nullptr, text, "", "");
                    explain->updateTexts();
                    explain->m_InRequested = true;
                    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                    explain->m_HeldByMenu = true;
                    explain->m_Shown = true;
                }
            } else {
                Explain* explain = ui::g_Manager->m_Explain;
                if (explain != nullptr) {
                    explain->out(1);
                }
            }
        }
        if (cellState == 0) {
            u8 enabled = IsCellActive(cell);
            if (cell->m_Selected && enabled) {
                cellState = 1;
            }
        } else if (cellState == 1) {
            cellState = 2;
        }
    }

    if (!m_CellsActive || !m_StateActive) {
        return;
    }
    if (m_Wait > 0) {
        m_Wait--;
    } else {
        switch (m_State) {
            case STATE_CHOOSE:
                updateCursor();
                if (msg::g_Manager->m_DebugDraw) {
                    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.75f);
                    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
                }
                break;
            case STATE_PUSH:
                waitButtonsAnimEnd();
                break;
            case STATE_OUT:
                m_Wait = 10;
                startOut();
                m_State++;
                break;
            case STATE_END:
                m_State = STATE_CLOSED;
                break;
        }
    }
    // The finger points at the row the cursor is on.
    if (m_CursorRow >= 0 && static_cast<size_t>(m_CursorRow) < m_Cells.size()) {
        std::string lct = std::string("Lct_Btn") + std::to_string(m_CursorRow + 1);
        const nn::util::Vector3f& pos = m_Layer.getLocatorPos(lct.c_str(), "Lct_C_");
        if (m_CursorFinger.m_Model != nullptr) {
            m_CursorFinger.m_Model->m_Translate = math::Vec3(pos)._v;
        }
    }
}

/** Shows the layer and its parts. */
// FAKE: a copy of Layer::show in this file: the compiler inlines it earlier than Layer::show itself, as in the
// original.
static inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Whether both pads of `pair` are held. */
static inline bool IsPadPairHeld(u32 pair) {
    return (hid::g_Manager->m_PadHold & pair) == pair;
}
/** Whether one of the buttons `pad` is pressed or repeats. */
static inline bool IsPadRepeated(u32 pad) {
    return (hid::g_Manager->m_PadRepeat & pad) != 0;
}

/** Moves the cursor with the pad, and decides or cancels. */
void Selector::updateCursor() {
    if (m_Answered) {
        return;
    }

    // A direction counts when it repeats and the two pads it pairs with are not both held.
    bool left = (!IsPadPairHeld(hid::PAD_LEFT | hid::PAD_LS_RIGHT) && IsPadRepeated(hid::PAD_LEFT)) ||
                (!IsPadPairHeld(hid::PAD_RIGHT | hid::PAD_LS_LEFT) && IsPadRepeated(hid::PAD_LS_LEFT));
    bool right = (!IsPadPairHeld(hid::PAD_RIGHT | hid::PAD_LS_LEFT) && IsPadRepeated(hid::PAD_RIGHT)) ||
                 (!IsPadPairHeld(hid::PAD_LEFT | hid::PAD_LS_RIGHT) && IsPadRepeated(hid::PAD_LS_RIGHT));
    bool up = (!IsPadPairHeld(hid::PAD_UP | hid::PAD_LS_DOWN) && IsPadRepeated(hid::PAD_UP)) ||
              (!IsPadPairHeld(hid::PAD_DOWN | hid::PAD_LS_UP) && IsPadRepeated(hid::PAD_LS_UP));
    bool down = (!IsPadPairHeld(hid::PAD_DOWN | hid::PAD_LS_UP) && IsPadRepeated(hid::PAD_DOWN)) ||
                (!IsPadPairHeld(hid::PAD_UP | hid::PAD_LS_DOWN) && IsPadRepeated(hid::PAD_LS_DOWN));

    if (m_AnswerWait - 1 >= 0) {
        m_AnswerWait--;
    }

    if (!m_Opened) {
        return;
    }

    if (!m_Window.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_Window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }

    if (!m_CursorFinger.m_Parts.empty()) {
        if (m_SelectAnimRequested) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Select", 0);
            m_SelectAnimRequested = false;
        }
        bool shown = m_CursorFinger.isShown();
        ShowLayer(m_CursorFinger);
        if (!shown) {
            m_CursorFinger.update();
        }
    }

    s32 prev = m_CursorRow;
    s32 rowsPerCol = m_ColumnRows;
    s32 col = prev % rowsPerCol;
    if (up && col > 0) {
        m_CursorRow = prev - 1;
    }
    s32 last = m_Cells.size() - 1;
    if (down) {
        s32 maxInCol = rowsPerCol - 1;
        if (last < maxInCol) {
            maxInCol = last;
        }
        if ((m_CursorRow % rowsPerCol) < maxInCol) {
            m_CursorRow++;
        }
    }
    if (left && m_CursorRow >= rowsPerCol) {
        s32 next = m_CursorRow - rowsPerCol;
        if (next < 0) {
            next = 0;
        }
        m_CursorRow = next;
    }
    if (right && m_CursorRow < static_cast<s32>(m_Cells.size()) - rowsPerCol) {
        s32 next = m_CursorRow + rowsPerCol;
        if (next >= last) {
            next = last;
        }
        m_CursorRow = next;
    }

    if (prev != m_CursorRow) {
        playButtonAnim(prev, "Btn_Select_Talk_Default", 0);
        playButtonAnim(m_CursorRow, "Btn_Select_Talk_Select", 0);
        m_AnswerWait = 0;
        snd::se::Play("CmdUI", "SE_SYS_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }

    if (m_AnswerWait > 0) {
        return;
    }

    u32 trigger = hid::g_Manager->m_PadTrigger;
    if (trigger & hid::PAD_A) {
        if (static_cast<size_t>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            if (m_DisabledChoice == getRowChoice(m_CursorRow)) {
                snd::se::Play("CmdUI", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                return;
            }
            playDecideSE(m_CursorRow == m_CancelRow);
            s32 cursor = m_CursorRow;
            m_Answered = true;
            m_Cursor = cursor;
            m_State = STATE_PUSH;
            return;
        }
    }
    if (trigger & hid::PAD_X) {
        if (static_cast<size_t>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled &&
            m_Cells[m_CursorRow]->m_CanX) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            playDecideSE(m_CursorRow == m_CancelRow);
            s32 cursor = m_CursorRow;
            m_Answered = true;
            m_AnsweredWithX = true;
            m_Cursor = cursor;
            m_State = STATE_PUSH;
            return;
        }
    }
    if (m_CanCancel) {
        if (m_CancelPlusMinus ? (trigger & (hid::PAD_B | hid::PAD_MINUS | hid::PAD_PLUS)) != 0
                              : (trigger & hid::PAD_B) != 0) {
            playCancelSE();
            if (m_CancelRow >= 0) {
                if (m_CursorRow != m_CancelRow) {
                    playButtonAnim(m_CursorRow, "Btn_Select_Talk_Default", 0);
                }
                m_CursorRow = m_CancelRow;
                playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            }
            m_Cursor = m_CancelRow;
            m_Answered = true;
            m_State = STATE_PUSH;
        }
    }
}

/** Goes to the next state once the animations of all six buttons have ended. */
void Selector::waitButtonsAnimEnd() {
    for (s32 row = 0; row < ROW_COUNT; row++) {
        if (!isButtonAnimEnd(row)) {
            return;
        }
    }
    m_State++;
}

/** The choice that row `row` stands for, 0 when there is no such row. */
s32 Selector::getRowChoice(s32 row) {
    s32 index = 0;
    for (s32 i = 0; i < 32; i++) {
        if (m_Choices & (1u << i)) {
            if (index == row) {
                return i;
            }
            index++;
        }
    }
    return 0;
}

/** Adds a row with the first `length` characters of `text` and its cell, null once there are six rows. */
Selector::Cell* Selector::addRow(const char16_t* text, s32 length) {
    if (m_RowCount >= ROW_COUNT) {
        return nullptr;
    }
    Row& row = m_Rows[m_RowCount];
    s32 count = length < 0x80 ? length : 0x80;
    for (s32 i = 0; i < count; i++) {
        row.m_Text[i] = text[i];
    }
    row.m_Length = count;
    Cell* cell = new Cell(this);
    cell->m_Node = g_SceneNodes->addNode("cell");
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(msg::AsU16(text));
    bool done = false;
    while (!done) {
        s32 c = reader.Next();
        switch (c) {
        case 0:
        case u'\n':
            done = true;
            break;
        case LMS_CHAR_TAG: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            const void* data = reader.GetCurrentPos();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == msg::TAG_GROUP_CONTROL && type == msg::TAG_CHOICE_EXPLAIN) {
                const u16* params = static_cast<const u16*>(data);
                // Read before the buffer is cleared.
                s32 paramLength = params[0] >> 1;
                char buf[0x100] = {};
                nn::util::ConvertStringUtf16NativeToUtf8(buf, sizeof(buf), params + 1, paramLength);
                cell->m_Texts[1] = buf;
                // FAKE: leaves the loop directly; with a flag, the address of m_Texts[1] would be computed before it.
                goto end;
            }
            break;
        }
        case LMS_CHAR_TAG_END:
            reader.Next();
            reader.Next();
            break;
        }
    }
end:
    m_Cells.emplace_back(cell);
    m_RowCount++;
    return cell;
}

/**
 * Takes the choices of message `label` that `choices` offers, one row per line, with `values` inserted when
 * given.
 */
void Selector::setup(const char* label, const msg::pm2::InsertValues* values, u32 choices) {
    m_Label = label;
    m_Choices = choices;
    char16_t buffer[0x400];
    const char16_t* text = msg::AsChar16(msg::g_Manager->getText(label));
    s32 length = msg::g_Manager->getTextSize(label) >> 1;
    if (values != nullptr) {
        length = msg::pm2::ExpandText(*values, buffer, sizeof(buffer), label);
        text = buffer;
    }
    // One row per line, the offered ones only.
    s32 line = 0;
    const char16_t* start = text;
    while (length > 0) {
        const char16_t* next = readRow(start);
        s32 lineLength = static_cast<s32>(next - start);
        if (choices & (1u << line)) {
            addRow(start, lineLength - 1);
        }
        length -= lineLength;
        line++;
        start = next;
    }
    readRow(text);
}

/**
 * Reads one line of the choices and returns the start of the next. A cursor tag in it names the row the cursor
 * starts on and the choice that B picks (negative: B does nothing).
 */
const char16_t* Selector::readRow(const char16_t* text) {
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(msg::AsU16(text));
    for (;;) {
        s32 c = reader.Next();
        switch (c) {
        case 0:
        case u'\n':
            return static_cast<const char16_t*>(reader.GetCurrentPos());
        case LMS_CHAR_TAG: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            const void* data = reader.GetCurrentPos();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == msg::TAG_GROUP_CONTROL && type == msg::TAG_CHOICE_CURSOR) {
                const s32* params = static_cast<const s32*>(data);
                if (!m_Cells.empty()) {
                    s32 row = std::max(params[0], 0);
                    s32 maxRow = static_cast<s32>(m_Cells.size());
                    m_CursorRow = row < maxRow ? row : maxRow - 1;
                }
                s32 choice = params[1];
                m_CanCancel = choice >= 0;
                s32 index = choice;
                if (choice >= 0) {
                    index = -1;
                    for (s32 i = 0; i <= choice; i++) {
                        if (m_Choices & (1u << i)) {
                            index++;
                        }
                    }
                }
                m_CancelRow = index;
            }
            break;
        }
        case LMS_CHAR_TAG_END:
            reader.Next();
            reader.Next();
            break;
        }
    }
}

/** Takes the explanation window away if the selector showed it, frees the cells and asks for destruction. */
void Selector::close() {
    if (m_ShowsExplain && g_Manager->m_Explain != nullptr) {
        g_Manager->m_Explain->out(1);
    }
    for (Cell* cell : m_Cells) {
        delete cell;
    }
    m_Cells.clear();
    m_CellsActive = false;
    m_StateActive = false;
    m_Decided = false;
    m_Answered = false;
    m_RowCount = 0;
    m_Destroy = true;
}

/** The choice the cursor is on, the cursor itself when it is off the list. */
s32 Selector::getChoice() {
    s32 cursor = m_Cursor;
    if (cursor >= 0) {
        s32 index = 0;
        for (s32 i = 0; i < 32; i++) {
            if (m_Choices & (1u << i)) {
                if (cursor == index) {
                    return i;
                }
                index++;
            }
        }
    }
    return cursor;
}

/** The index kept in the cell of choice `choice`, -1 for no choice. */
s32 Selector::getChoiceIndex(s32 choice) {
    if (choice == -1) {
        return -1;
    }
    s32 index = 0;
    if (choice >= 0) {
        for (s32 i = 0; i < 32; i++) {
            if (m_Choices & (1u << i)) {
                if (i == choice) {
                    break;
                }
                index++;
            }
        }
    }
    return m_Cells[index]->m_Index;
}

/** Shows the coins of the choices set in `mask` on the rows, in order. */
void Selector::setRowCoins(const s32* coins, u32 mask) {
    s32 row = 0;
    for (s32 i = 0; i < 8; i++) {
        if (row >= m_RowCount) {
            break;
        }
        if (mask & (1u << i)) {
            m_Rows[row++].m_Coins = coins[i];
        }
    }
}

/** Shows the Pianta tokens of the choices set in `mask` on the rows, in order. */
void Selector::setRowMonte(const s32* monte, u32 mask) {
    s32 row = 0;
    for (s32 i = 0; i < 8; i++) {
        if (row >= m_RowCount) {
            break;
        }
        if (mask & (1u << i)) {
            m_Rows[row++].m_Monte = monte[i];
        }
    }
}

/**
 * Plays the closing sound, hides the cursor, plays the window's closing animation and empties the cells'
 * second texts.
 */
void Selector::startOut() {
    if (!m_CloseSE.empty()) {
        snd::se::Play("", m_CloseSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_CursorFinger.hideOutOfLine();
    m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
    for (Cell* cell : m_Cells) {
        cell->m_Texts[1] = "";
    }
}

/** Plays the decision sound, or the cancel sound when `cancel` and the selector has one. */
void Selector::playDecideSE(bool cancel) {
    if (cancel) {
        if (!m_CancelSE.empty()) {
            snd::se::Play("CmdUI", m_CancelSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (!m_DecideSE.empty()) {
            snd::se::Play("CmdUI", m_DecideSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("CmdUI", "SE_SYS_Decide_Normal", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (!m_DecideSE.empty()) {
        snd::se::Play("CmdUI", m_DecideSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("CmdUI", "SE_SYS_Decide_Normal", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** Plays the selector's cancel sound, or the common one. */
void Selector::playCancelSE() {
    if (!m_CancelSE.empty()) {
        snd::se::Play("CmdUI", m_CancelSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("CmdUI", "SE_SYS_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

}  // namespace hud
}  // namespace ui
