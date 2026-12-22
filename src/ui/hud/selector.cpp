// The HUD's level-up and counter helpers and the selector (ui::hud::Selector).

#include "ui/hud/selector.h"
#include "fake.h"

#include <cstring>
#include <string>

#include "msg/manager.h"
#include "font/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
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
#include "ui/hud/hud_3.h"
#include "ui/hud/select_window.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "script/gor_Irai.h"
#include "sys/qqsort.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/item/data.h"
#include "wld/res/res.h"

struct FieldData {
    const char* m_Id;
    f32 m_Float;
    const char* m_String;
};
const FieldData* GetParameter(const char* id, s32 offset);

using pouch::g_PouchData;

namespace ui {
namespace hud {

// ---- The msg::pm2 select core, the select window's helpers and the counter windows
// (0x71009702a0-0x7100977870). Names after the GameCube winmgr and evt_window
// (NAME_PROVENANCE.md).

namespace {

// The select window's work.
inline SelectWork* GetSelectWork() {
    return g_Manager->m_SelectWindow->m_Work;
}

// The index of the item called `name` in the item table, 0 for an empty name, -1 when the table
// does not have it (wld::fld::data::GetItemIndex, inlined).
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

// The counter windows' state (0x7102604880 tells whether g_CounterEntries is set up), the
// counter the window natives open (0x7102604840), and the frames before the next coin sound
// (0x7102604850; GC coinwin_se_wait).
// Hidden: main defines them in this unit and reaches them directly.
extern __attribute__((visibility("hidden"))) bool g_CounterReady;
extern __attribute__((visibility("hidden"))) CounterWork g_CounterWork;
extern __attribute__((visibility("hidden"))) s32 g_CounterSEWait;
// What a counter window is (0x7100ef2d00).
extern __attribute__((visibility("hidden"))) const CounterDesc s_CounterDesc;

}  // namespace hud
}  // namespace ui

// The help text, as UTF-8 (0x7102604890).
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];

namespace msg {
namespace pm2 {

// The window `*window` names, its index read first (main reads the index, then the manager).
static inline ui::hud::MessageWindow& WindowOf(s32* window) {
    s32 index = *window;
    return ui::hud::g_MessageWindowManager->m_Windows[index];
}

// 0x7100970c90
// FAKE: noinline (docs/FAKES.md): keeps ThinLTO from inlining or inferring constant return.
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
            // FAKE: empty barrier keeps the `label = g_HelpText` join block (main forms the address there).
            FAKE_BARRIER();
            ownerLabel = label;
            label = g_HelpText;
        } else {
            ownerLabel = "DIRECT";
        }
        WindowParam* mutableParam = const_cast<WindowParam*>(param);
        // FAKE (docs/FAKES.md): the param stores inside the copy's initializer, after its lifetime starts, so the
        // copy's load of the label is forwarded from the store (main stores the register, no reload).
        {
            WindowParam copy = (mutableParam->label = ownerLabel, mutableParam->reserved0 = 5,
                                mutableParam->reserved1 = cursor, *param);
            *window = ui::hud::EntryMessage(label, nullptr, 0x14, &copy);
        }
        ui::hud::MessageWindow& win = WindowOf(window);
        // One load of the position before the switch (main's `ldr q0` sits in the bit-test block).
        math::Vec3 p = *pos;
        switch (win.m_Type) {
        case 0: case 2: case 3: case 4: case 6: case 7: case 8: case 9: case 10: {
            win.m_Width = p.get_x();
            win.m_Height = p.get_y();
            break;
        }
        case 5: {
            win.m_Width = p.get_x();
            win.m_Height = p.get_y();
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
    // Without an owner the choice is not read, but the open flag is still tested (main tests the flags it read first).
    if (WindowOf(window).m_Owner != nullptr && *WindowOf(window).m_Owner != nullptr) {
        *result = WindowOf(window).m_Selector->getChoice();
    }
    if ((WindowOf(window).m_Flags & ui::hud::MessageWindow::FLAG_OPEN) != 0) {
        ui::hud::MessageWindow& win = WindowOf(window);
        // FAKE (docs/FAKES.md): an owner slot is 0x10 bytes (the owner, then a u32 EntryMessage sets to 1).
        if (ui::hud::MessageWindowOwner** slot = win.m_Owner) {
            delete *slot;
            *slot = nullptr;
            reinterpret_cast<u32*>(slot)[2] = 0;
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

// 0x7100970770
// FAKE: noinline (docs/FAKES.md): keeps ThinLTO from importing it, so ItemSelect_Create does not
// learn that it only reads `addItem` and keeps the temporary's destructor as main does.
__attribute__((noinline)) void OpenItemSelectWindow(const s32* items, std::string addItem) {
    s32 item = FindSelectItem(addItem);
    SelectValue kind;
    kind.type = SELECT_VALUE_LIST;
    kind.value.list = items;
    OpenSelectWindow(kind, item, 1, false, false);
}

// 0x7100970860
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from ItemSelectIndex_Create/CreateDiscard.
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

// Opens the select window of kind `type` (SELECT_VALUE_NULL or an int kind). Inlined into
// SelectIndex_Create at link time, so it has no address of its own in main.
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

// 0x7100970980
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
    } else if (select->addItem != 0 && select->cursor == 0 && (flags & WORK_ADD_ITEM)) {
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

// The label of the chosen row: the item's id for an item row, the string itself for kinds 20 and 21,
// "" for none (kind 24 keeps the label as it is).
// The window's kind for AssignSelectLabel: RunSelectWindow's own type argument (main does not read
// the window back), or the open window's kind (RunOpenedSelectWindow). Read only when the row has a
// value.
struct SelectKindOfType {
    s32 type;
    s32 operator()() const { return type; }
};
struct SelectKindOfWork {
    s32 operator()() const { return GetSelectWork()->getKindIndex(); }
};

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
            if (kind == 20 || kind == 21) {
                const char* str = nullptr;
                if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
                    results[1].type == SELECT_VALUE_STRING) {
                    str = reinterpret_cast<const char*>(results[1].value.i);
                }
                label->assign(str);
            } else if (kind != 24) {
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

// 0x7100970b10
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

// 0x7100970de0
s32 RunOpenedSelectWindow(bool create, void** work, s32* index, std::string* label) {
    if (create) {
        SelectWork* select = GetSelectWork();
        select->flags &= ~(WORK_DECIDED | WORK_CANCELLED | WORK_CLOSED | WORK_PRESS_Y);
        if (select->closeRequests >= 5) {
            select->closeRequests = 4;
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

// 0x71009710d0
void OpenCounter(s32 kind, CounterWork** work) {
    g_CounterWork.kind = kind;
    s32 index;
    CounterEntry* entry = g_CounterEntries;
    // The first free entry.
    // FAKE: the flag read as a byte compared with 1 (main's cmp #1; a bool load is tested by its bit).
    s32 count = *reinterpret_cast<const u8*>(&g_CounterReady) == 1 ? COUNTER_ENTRY_COUNT : 0;
    for (index = 0; index < count; index++, entry++) {
        if (!(entry->flags & COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = 0;
    entry->timer = 0;
    entry->desc = &s_CounterDesc;
    entry->rect[0] = s_CounterDesc.rect[0];
    entry->rect[1] = s_CounterDesc.rect[1];
    entry->rect[2] = s_CounterDesc.rect[2];
    entry->rect[3] = s_CounterDesc.rect[3];
    entry->priority = 0;
    entry->param0 = nullptr;
    entry->param = 0;
    g_CounterWork.entry = index;
    g_CounterWork.frame = 0;
    // FAKE: (docs/FAKES.md) each branch keeps its own g_PouchData load and field address (main's
    // per-case `add`, then one shared ldrsh); without the FAKE_VALUEs the three offsets become a table.
    // The coin case comes first so it is the block after the tests.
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
        counter.param0 = &g_CounterWork;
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

inline const nn::util::MatrixRowMajor4x3f& CounterIdentityMtx() {
    static const nn::util::MatrixRowMajor4x3f s_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    return s_Mtx;
}

// 0x7100971260
void CounterDisp(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    CounterWork* work = static_cast<CounterWork*>(entry->param0);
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

// 0x71009715c0
void CounterMain() {
    // FAKE: the flag read as a 1-bit integer (an `i1` load: see wld::fld::Manager::releaseMap).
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
        case 0:
            // Slides.
            switch (entry->state) {
            case 0:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->offset = IntplValue(30.0f, 0.0f, 0xd, entry->timer, s_Frames, false);
                entry->scale = IntplValue(0.0f, 1.0f, 0xd, entry->timer, s_Frames, false);
                entry->timer++;
                entry->alpha = 0xff;
                if (entry->timer > s_Frames) {
                    entry->state = 0;
                }
                break;
            case COUNTER_STATE_CLOSE:
                entry->offset = IntplValue(0.0f, 30.0f, 0xd, entry->timer, s_Frames, false);
                entry->scale = IntplValue(1.0f, 0.0f, 0xd, entry->timer, s_Frames, false);
                entry->timer++;
                entry->alpha = 0xff;
                if (entry->timer > s_Frames) {
                    entry->flags &= ~COUNTER_ENTRY_SHOWN;
                    entry->state = 0;
                    if (entry->flags & COUNTER_ENTRY_CLOSING) {
                        entry->flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
                break;
            }
            break;
        case 1:
            // Fades.
            switch (entry->state) {
            case 0:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->offset = 0.0f;
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->scale = IntplValue(0.0f, 1.0f, 0xd, entry->timer, s_Frames, false);
                entry->alpha = IntplValue(0.0f, 255.0f, 0xd, entry->timer, s_Frames, false);
                entry->timer++;
                if (entry->timer > s_Frames) {
                    entry->state = 0;
                }
                break;
            case COUNTER_STATE_CLOSE:
                entry->scale = 1.0f;
                entry->offset = 0.0f;
                entry->alpha = IntplValue(255.0f, 0.0f, 0xd, entry->timer, s_Frames, false);
                entry->timer++;
                if (entry->timer > s_Frames) {
                    entry->flags &= ~COUNTER_ENTRY_SHOWN;
                    entry->state = 0;
                    if (entry->flags & COUNTER_ENTRY_CLOSING) {
                        entry->flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
                break;
            }
            break;
        case 2:
            // At once.
            switch (entry->state) {
            case 0:
                entry->flags &= ~COUNTER_ENTRY_ANIMATING;
                break;
            case COUNTER_STATE_OPEN:
                entry->flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry->alpha = 0xff;
                entry->offset = 0.0f;
                entry->state = 0;
                entry->scale = 1.0f;
                break;
            case COUNTER_STATE_CLOSE:
                entry->flags &= ~COUNTER_ENTRY_SHOWN;
                entry->alpha = 0xff;
                entry->offset = 0.0f;
                entry->state = 0;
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
            // The window's matrix, a rotation about z by the offset: the GameCube draw it fed is gone.
            math::Mtx43 mtx;
            mtx.SetRotateAxis('z', entry->offset);
            static_cast<void>(math::Mtx43::Identity());
            if (entry->desc->disp != nullptr) {
                entry->desc->disp(entry);
            }
        }
    }
}

// 0x71009719b0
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
    // The scroll arrows of the GameCube draw are gone: only their timing tests are left.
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

// The seven partners in select-window row order (GC party_id).
const u16 s_PartyIds[7] = {1, 2, 5, 4, 6, 3, 7};

}  // namespace

// Pointers to Mario's max HP/FP/BP stored by OpenSelectWindow for GetSelectResult (0x7102604858).
__attribute__((visibility("hidden"))) s16* s_MarioStats[3];

namespace {

struct SelectDesc {
    u16 count;
    const CounterDesc* descs;
};

#define COUNTER_CB(fn) reinterpret_cast<void (*)(CounterEntry*)>(fn)

const CounterDesc s_ItemWindowDescs[3] = {
    {0, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectDisp)},
    {2, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {0, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SetSelectItemHelp},
};

const CounterDesc s_PartyWindowDescs[3] = {
    {0, 4, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), SelectPartyMain},
    {2, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {0, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SelectPartyHelp},
};

const CounterDesc s_MarioWindowDescs[3] = {
    {0, 5, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), SelectMarioMain},
    {2, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {0, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SelectMarioHelp},
};

const CounterDesc s_BadgeShopDescs[3] = {
    {0, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectDisp)},
    {2, 0, 8, {-280, 120, 240, 69}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
    {0, 0, 8, {-240, -130, 500, 80}, 0xffffffff, HelpMain, SetSelectItemHelp},
};

const CounterDesc s_PerfectDescs[2] = {
    {0, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {2, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

const CounterDesc s_NewsDescs[2] = {
    {0, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {2, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

const CounterDesc s_TitleOnlyDescs[2] = {
    {0, 1, 8, {-24, 116, 300, 240}, 0xffffffff, COUNTER_CB(SelectMain), COUNTER_CB(SelectTitleDisp)},
    {2, 0, 8, {-280, 120, 240, 45}, 0xffffffff, nullptr, COUNTER_CB(SelectHelpMain)},
};

#undef COUNTER_CB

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

// Reads a SelectValue as an integer index/value (including SELECT_VALUE_LIST pointers).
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

// Checks whether a SelectValue equals `target` (comparing 64 bits for STRING/LIST, 32 bits for INT/FLOAT).
inline bool IsKindValue(const SelectValue& val, s32 target) {
    if (val.type == SELECT_VALUE_INT) {
        return static_cast<s32>(val.value.i) == target;
    } else if (val.type == SELECT_VALUE_FLOAT) {
        return static_cast<s32>(val.value.f) == target;
    } else if (val.type == SELECT_VALUE_STRING || val.type == SELECT_VALUE_LIST) {
        return val.value.i == target;
    } else {
        return target == 0;
    }
}

// The two bits of badge `index` in `bits`, the form the badge shop's own unit uses (mask from a packed
// 64-bit table, not badgeshop::GetKind's switch).
inline s32 GetBadgeKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    s32 shift = slot * 2;
    u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
    return (bits[(s16)index / 4] & mask) >> shift;
}

// Clears a SelectWork before repopulating it in OpenSelectWindow.
inline void ResetSelectWork(SelectWork* work) {
    work->flags = 0;
    work->kind.type = SELECT_VALUE_INT;
    work->kind.value.i = 0;
    std::memset(&work->closeRequests, 0, 0x990);
    work->rowHeight = 0.0f;
    work->hasLayout = false;
    work->rowPos = math::Vec3Static::Zero();
    work->basePos = work->rowPos;
}

// Allocates and initializes a free counter window entry for a select window component.
inline s32 OpenWindowEntry(const CounterDesc* desc, CounterEntry* entries, bool counterReady) {
    CounterEntry* entry = entries;
    s32 index = 0;
    if (counterReady) {
        while (index < COUNTER_ENTRY_COUNT && (entry->flags & COUNTER_ENTRY_ACTIVE)) {
            index++;
            entry++;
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
    entry->param0 = nullptr;
    entry->param = 0;
    return index;
}

// Finds the first row of `shopName` in wld::fld::data::s_UIShopData (and optionally its row count).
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

// 0x7100971d10
SelectWork* OpenSelectWindow(const SelectValue& kind, s32 arg1, s32 arg2, bool arg3, bool restoreCursor) {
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
    work->allowCancel = false;
    if (g_Manager->m_SelectWindow->m_BuildStep == 1) {
        g_Manager->m_SelectWindow->m_BuildStep = 2;
    }
    work->allowCancel = arg3;
    work->kind.type = kind.type;
    work->kind.value.i = kind.value.i;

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
    work->addItem = arg1;
    if (arg2 != 0) {
        work->flags |= WORK_ADD_ITEM;
    }
    if (descIndex < 0) {
        descIndex = 0;
    }

    const SelectDesc& desc = s_SelectDescs[descIndex];
    work->entryCount = desc.count;
    CounterEntry* entries = g_CounterEntries;
    bool counterReady = g_CounterReady;
    for (s32 i = 0; i < work->entryCount; i++) {
        s32 entryIdx = OpenWindowEntry(&desc.descs[i], entries, counterReady);
        work->entries[i] = entryIdx;
        if (entries[entryIdx].flags & COUNTER_ENTRY_ACTIVE) {
            entries[entryIdx].param0 = work;
        }
    }

    work->cursorPos.x = static_cast<f32>(desc.descs[0].rect[0]);
    work->cursorPos.y = static_cast<f32>(desc.descs[0].rect[1] - 54);

    switch (GetKindValue(kind)) {
    case 0: {
        work->itemCount = 0;
        if (arg1 != 0) {
            work->items[work->itemCount++].itemId = arg1;
        }
        for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->keyItems[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                bool hidden = false;
                for (s32 j = 0; j < static_cast<s32>(sizeof(g_HiddenKeyItems) / sizeof(g_HiddenKeyItems[0])); j++) {
                    if (static_cast<u16>(id) == static_cast<u16>(wld::fld::data::GetItemIndex(g_HiddenKeyItems[j]))) {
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
    case 1:
    case 2: {
        work->itemCount = 0;
        if (arg1 != 0) {
            work->items[work->itemCount++].itemId = arg1;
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
        if (IsKindValue(kind, 2) && work->itemCount > 2) {
            qqsort(&work->items[1], work->itemCount - 1, sizeof(SelectWork::Item), SelectCompType);
        }
        break;
    }
    case 3:
    case 28: {
        work->itemCount = 0;
        if (arg1 != 0) {
            work->items[work->itemCount++].itemId = arg1;
        }
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveBadges[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                s32 kindIdx = work->getKindIndex();
                if (kindIdx == 28 || kindIdx == 13) {
                    s32 equipped = wld::fld::data::GetItemIndex(std::string(g_PouchData->equipBadges[i]).c_str());
                    if (static_cast<u16>(id) == static_cast<u16>(equipped)) {
                        work->items[work->itemCount].flags |= 8;
                    }
                }
                SelectWork::Item& item = work->items[work->itemCount];
                item.itemId = id;
                item.pouchIndex = i;
                work->itemCount++;
            }
        }
        if (IsKindValue(kind, 28) && work->itemCount > 2) {
            qqsort(&work->items[1], work->itemCount - 1, sizeof(SelectWork::Item), SelectCompType);
        }
        break;
    }
    case 4:
    case 5:
    case 25: {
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
    case 6: {
        work->itemCount = 0;
        if (arg1 != 0) {
            work->items[work->itemCount++].itemId = arg1;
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
    case 7:
    case 8: {
        work->itemCount = 0;
        for (s32 i = 0; i < 7; i++) {
            if (g_PouchData->party[s_PartyIds[i]].joined) {
                work->items[work->itemCount].itemId = i;
                if (pouch::g_Switch->getGswf("GSWF_GOR_01_POWERUPYA_USTONE")) {
                    if (g_PouchData->party[s_PartyIds[i]].lv >= 2) {
                        work->items[work->itemCount].flags |= 3;
                    }
                } else {
                    if (g_PouchData->party[s_PartyIds[i]].lv > 0) {
                        work->items[work->itemCount].flags |= 3;
                    }
                }
                work->itemCount++;
            }
        }
        break;
    }
    case 9: {
        work->itemCount = 0;
        for (s32 i = 0; i < 7; i++) {
            u16 id = s_PartyIds[i];
            if (g_PouchData->party[id].joined && g_Manager->m_SelectWindow->m_Arg != id) {
                work->items[work->itemCount].itemId = i;
                if (g_PouchData->party[id].lv == 0) {
                    work->items[work->itemCount].flags |= 3;
                }
                work->itemCount++;
            }
        }
        break;
    }
    case 10: {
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
                work->items[i].flags |= *s_MarioStats[i] > s_MaxStats[i] ? 7 : 3;
            }
        }
        work->itemCount = 3;
        break;
    }
    case 11: {
        work->itemCount = 0;
        s_MarioStats[0] = &g_PouchData->maxHpBase;
        s_MarioStats[1] = &g_PouchData->maxFpBase;
        s_MarioStats[2] = &g_PouchData->maxBp;
        if (g_Manager->m_SelectWindow->m_Arg != 0) {
            work->items[work->itemCount].itemId = 0;
            if (*s_MarioStats[0] <= 5) {
                work->items[work->itemCount].flags |= 3;
            }
            work->itemCount++;
        }
        if (g_Manager->m_SelectWindow->m_Arg != 1) {
            work->items[work->itemCount].itemId = 1;
            if (*s_MarioStats[1] <= 5) {
                work->items[work->itemCount].flags |= 3;
            }
            work->itemCount++;
        }
        if (g_Manager->m_SelectWindow->m_Arg != 2) {
            work->items[work->itemCount].itemId = 2;
            if (*s_MarioStats[2] <= 3) {
                work->items[work->itemCount].flags |= 3;
            }
            work->itemCount++;
        }
        break;
    }
    case 12: {
        work->itemCount = 0;
        for (s32 i = 0; i < 0x200; i++) {
            s32 bargainCount = 0;
            for (s32 j = 0; j < badgeshop::g_Data->bargainKindNum; j++) {
                if (badgeshop::g_Data->bargainItems[j].itemNo == i) {
                    bargainCount++;
                }
            }
            s32 count = GetBadgeKind(g_PouchData->badgeShopWork.badgeTableThrow, i) - bargainCount;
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
    case 13: {
        work->itemCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            s32 id = wld::fld::data::GetItemIndex(std::string(g_PouchData->haveBadges[i]).c_str());
            if (static_cast<u16>(id) != 0) {
                s32 equipped = wld::fld::data::GetItemIndex(std::string(g_PouchData->equipBadges[i]).c_str());
                if (static_cast<u16>(id) == static_cast<u16>(equipped)) {
                    work->items[work->itemCount].flags |= 8;
                }
                work->items[work->itemCount].itemId = id;
                work->items[work->itemCount].pouchIndex = i;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompType);
        break;
    }
    case 14: {
        wld::fld::data::GetShopItemCount("badge_starmaniac_table");
        work->itemCount = 0;
        for (s32 i = 0; i < 0x200; i++) {
            if (GetBadgeKind(g_PouchData->badgeShopWork.badgeTableStarmaniac, i) != 0) {
                work->items[work->itemCount].itemId = i;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompStarPiece);
        break;
    }
    case 15: {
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
    case 16: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru100_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru100_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            work->items[work->itemCount].itemId = itemId;
            s32 price = entry.price;
            if (price <= 0) {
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
    case 17: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru_win_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru_win_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            work->items[work->itemCount].itemId = itemId;
            s32 price = entry.price;
            if (price <= 0) {
                price = wld::fld::data::GetItemTable()[itemId].price;
            }
            work->items[work->itemCount].value = price;
            work->itemCount++;
        }
        break;
    }
    case 18: {
        s32 count = wld::fld::data::GetShopItemCount("badge_bottakuru_dou_table");
        const wld::fld::data::UIShopData* shopData = FindShopStart("badge_bottakuru_dou_table");
        work->itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::data::UIShopData& entry = shopData[i];
            s32 itemId = wld::fld::data::GetItemIndex(entry.item);
            work->items[work->itemCount].itemId = itemId;
            s32 price = entry.price;
            if (price <= 0) {
                price = wld::fld::data::GetItemTable()[itemId].price;
            }
            work->items[work->itemCount].value = price;
            work->itemCount++;
        }
        break;
    }
    case 19: {
        wld::fld::data::GetShopItemCount("badge_bteresa_table");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_special");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_silver");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_gold");
        wld::fld::data::GetShopItemCount("badge_bteresa_table_card_platinum");
        work->itemCount = 0;
        for (s32 i = 0; i < 0x200; i++) {
            if (GetBadgeKind(g_PouchData->badgeShopWork.badgeItemTableBteresa, i) != 0) {
                s32 price = wld::fld::data::GetShopPrice("badge_bteresa_table", i);
                if (price <= 0) {
                    price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_special", i);
                }
                if (price <= 0) {
                    price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_silver", i);
                }
                if (price <= 0) {
                    price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_gold", i);
                }
                if (price <= 0) {
                    price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_platinum", i);
                }
                if (price <= 0) {
                    const wld::fld::item::ItemData* items = static_cast<const wld::fld::item::ItemData*>(
                        ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
                    price = (static_cast<u32>(items[i].price) * 2 + 2) / 3;
                }
                work->items[work->itemCount].itemId = i;
                work->items[work->itemCount].value = price;
                work->itemCount++;
            }
        }
        qqsort(work->items, work->itemCount, sizeof(SelectWork::Item), SelectCompBteresa);
        break;
    }
    case 20:
    case 21: {
        johoya::Flags* flags =
            johoya::g_Data.m_ReadFlags + (work->getKindIndex() == 20 ? johoya::FLAGS_PERFECT : johoya::FLAGS_LUIGI);
        work->itemCount = johoya::g_Data.m_Count;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
            if (johoya::GetFlag(flags, johoya::g_Data.m_Entries[i].m_No)) {
                work->items[i].flags |= 1;
            }
        }
        break;
    }
    case 22: {
        work->itemCount = 7;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
        }
        break;
    }
    case 23: {
        work->itemCount = 7;
        for (s32 i = 0; i < work->itemCount; i++) {
            work->items[i].itemId = i;
        }
        break;
    }
    case 24: {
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
    case 26: {
        work->itemCount = gor_Irai::g_Work->m_Num;
        s32 itemCount = 0;
        for (s32 i = 0; i < work->itemCount; i++) {
            s32 no = gor_Irai::g_Work->m_List[i];
            char flag[128];
            std::sprintf(flag, "GSWF_IRI_COMP_%02d", no);
            if (!pouch::g_Switch->getGswf(flag)) {
                work->items[itemCount].itemId = no;
                if (pouch::g_Switch->getGsw("GSW_IRI_NUM") == no) {
                    work->items[itemCount].flags |= 0x40;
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
                work->items[itemCount].flags |= 0x10;
                itemCount++;
            }
        }
        break;
    }
    case 27: {
        const wld::fld::data::UIAcMasterData* table = nullptr;
        wld::res::ResElf* uiElf = ::g_Wld->m_UiData.getAs<wld::res::ResElf>();
        if (uiElf->m_File != nullptr) {
            table = static_cast<const wld::fld::data::UIAcMasterData*>(
                uiElf->getSymbol("wld::fld::data::s_UIAcMasterData"));
        }
        if (table == nullptr || table->name == nullptr) {
            work->itemCount = 0;
            break;
        }
        s32 count = 0;
        do {
            count++;
        } while (table[count].name != nullptr);
        s32 itemCount = 0;
        for (s32 i = 0; i < count; i++) {
            if (wld::fld::data::IsAcMasterOpen(i)) {
                work->items[itemCount++].itemId = i;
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
            if (arg1 != 0) {
                work->items[work->itemCount++].itemId = arg1;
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

// 0x7100974fe0
static inline const wld::fld::item::ItemData& GetSelectItemData(const SelectWork::Item* item) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table[static_cast<u16>(item->itemId)];
}

// 0x7100974fe0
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

// 0x71009750f0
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

// 0x71009752d0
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

// Store a value and its type tag into a result of GetSelectResult.
inline void SetSelectInt(SelectValue& value, s64 i) {
    value.type = SELECT_VALUE_INT;
    value.value.i = i;
}

inline void SetSelectString(SelectValue& value, const char* string) {
    value.type = SELECT_VALUE_STRING;
    value.value.string = string;
}

}  // namespace

// 0x71009752f0
// FAKE: weak (docs/FAKES.md): main does not inline it into RunSelectWindow or RunOpenedSelectWindow,
// and their calls still load the ignored work argument (`ldr x0, [..]`), as for a function of another
// unit. A plain definition here lets dead-argument elimination drop that load; a weak one is neither
// inlined nor changed at its call sites.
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
    // FAKE: __builtin_constant_p is false here and folds only at the link (docs/FAKES.md), which puts
    // the uses of itemId in source order, as for a value from a getter inlined at the link. The order
    // decides which case converts the index from its 32-bit copy (main's `mov w8, w21` in case 27).
    u16 item = static_cast<u16>(select->items[select->cursor].itemId);
    u16 itemId = __builtin_constant_p(item) ? 0 : item;
    s32 kind = select->getKindIndex();
    static const char* const s_StatNames[3] = {"HP", "FP", "BP"};
    static const s32 s_StatSteps[3] = {5, 5, 3};

    // Cases 15, 17, 18 and 19 are written out one by one: their code is the same and is merged only
    // after register allocation.
    switch (kind) {
    case 7:
    case 8:
    case 9: {
        SetSelectInt(results[1], s_PartyIds[itemId]);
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
    case 10: {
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
    case 11: {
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
    case 12: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].price);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 13: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].tradePrice);
        SetSelectInt(results[4], select->cursor);
        break;
    }
    case 14: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], wld::fld::data::GetItemTable()[itemId].starPiecePrice);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 15: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 16: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 17: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 18: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 19: {
        SetSelectInt(results[1], itemId);
        SetSelectString(results[2], wld::fld::data::GetItemTable()[itemId].labelName);
        SetSelectInt(results[3], select->items[select->cursor].value);
        SetSelectInt(results[4], wld::fld::data::GetItemTable()[itemId].needBp);
        break;
    }
    case 20: {
        std::sprintf(johoya::g_Data.m_Label, "%s_%04d", johoya::g_Data.m_Prefix,
                     johoya::g_Data.m_Entries[itemId].m_No);
        johoya::g_Data.m_Index = itemId;
        SetSelectString(results[1], johoya::g_Data.m_Label);
        SetSelectString(results[2], johoya::g_PerfectNews[johoya::g_Data.m_Entries[itemId].m_No].title);
        SetSelectInt(results[3], 0);
        // main tests only the low 16 bits of GetFlag's result.
        if (static_cast<s16>(johoya::GetFlag(johoyaFlags + johoya::FLAGS_PERFECT,
                                             johoya::g_Data.m_Entries[itemId].m_No))) {
            SetSelectInt(results[4], 0);
        } else {
            SetSelectInt(results[4], johoya::g_Data.m_Entries[itemId].m_Cost);
        }
        break;
    }
    case 21: {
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
    case 22:
    case 23:
        SetSelectInt(results[1], itemId);
        break;
    case 24:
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
    case 26:
        SetSelectInt(results[1], itemId);
        gor_Irai::g_Wrk00 = itemId;
        break;
    case 27:
        SetSelectInt(results[1], itemId);
        break;
    default:
        break;
    }
    return 1;
}

// 0x7100976fd0
void PlaySelectDecideSE();

// FAKE: u32-argument alias of SelectWork::updateCursorPos (docs/FAKES.md): the signature
// mismatch keeps ThinLTO from inlining the call, so it stays out-of-line as in main.
void SelectWorkUpdateCursorPos(SelectWork* work, u32 immediate) asm("_ZN2ui3hud10SelectWork15updateCursorPosEb");

// 0x71009762e0
void SelectMain() {
    SelectWork* work = g_Manager->m_SelectWindow->m_Work;
    u32 repeat = pouch::g_PouchData->buttonRepeat[0];
    bool upRep = (repeat & 0x40) || (pouch::g_PouchData->stickRepeat[0] & 0x10000);
    bool downRep = (repeat & 0x80) || (pouch::g_PouchData->stickRepeat[0] & 0x20000);
    u32 trig = pouch::g_PouchData->buttonTrigger;
    bool upTrig = (trig & 0x40) || (pouch::g_PouchData->stickTrigger & 0x10000);
    bool downTrig = (trig & 0x80) || (pouch::g_PouchData->stickTrigger & 0x20000);

    auto updateScrollAndCursor = [&]() {
        f32 targetScroll = static_cast<f32>(work->top) * work->rowHeight;
        f32 scroll = work->scroll;
        f32 diff = targetScroll - scroll;
        if (diff > 300.0f) {
            scroll = targetScroll + 300.0f;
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

    switch (work->closeRequests) {
    case 0: {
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
        snd::se::Play("CmdUI", "SE_SYS_Window_Item_Open", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        if ((work->getKindIndex() & ~3) != 8 && pouch::g_PouchData->side == 0) {
            g_StatusWork.flags = (g_StatusWork.flags & ~0xfau) | 0x50u;
        }
        SelectWindow* win = g_Manager->m_SelectWindow;
        if (!win->m_WindowLayer.m_Parts.empty() && win->m_WindowLayer.m_Model != nullptr) {
            win->m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        g_Manager->m_SelectWindow->hideRows();
        work->closeRequests++;
        break;
    }
    case 1: {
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
        if (data->pad_58[0] != 0) {
            if (Explain* explain = g_Manager->m_Explain) {
                explain->m_InRequested = true;
                explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                explain->m_Ending = false;
                explain->m_Shown = true;
                explain->m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
            }
        }
        bool showLine = (kind == 2 || kind == 0x1c);
        g_Manager->m_SelectWindow->m_ShowLine = showLine;
        win->m_WindowLayer.playAnim(showLine ? "Wdw_Select_Item_Line_On" : "Wdw_Select_Item_Line_Off", 3, false, false,
                                    false);
        g_Manager->m_SelectWindow->updateScrollAnim();
        SelectWindow* w = g_Manager->m_SelectWindow;
        math::Vec3& basePos = work->basePos;
        math::Vec3& rowPos = work->rowPos;
        if (!w->m_WindowLayer.m_Parts.empty()) {
            gfx::lct::Locator* pos1 = w->m_WindowLayer.findLocator("Lct_Pos_01");
            gfx::lct::Locator* pos2 = w->m_WindowLayer.findLocator("Lct_Pos_02");
            basePos = pos1->m_WorldPos;
            rowPos = pos2->m_WorldPos;
        } else {
            const math::Vec3& zero = math::Vec3Static::Zero();
            rowPos = zero;
            basePos = zero;
        }
        // FAKE: FAKE_CLOBBER (docs/FAKES.md): keeps rowHeight reading basePos/rowPos from memory as in main.
        FAKE_CLOBBER();
        work->rowHeight = basePos.get_y() - rowPos.get_y();
        g_Manager->m_SelectWindow->updateScrollBar();
        work->closeRequests++;
        break;
    }
    case 2: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        if (!win->m_WindowLayer.m_Parts.empty()) {
            if (win->m_WindowLayer.m_Model != nullptr) {
                win->m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f)._v;
            }
        }
        SelectWindow* w = g_Manager->m_SelectWindow;
        math::Vec3& basePos = work->basePos;
        math::Vec3& rowPos = work->rowPos;
        if (!w->m_WindowLayer.m_Parts.empty()) {
            gfx::lct::Locator* pos1 = w->m_WindowLayer.findLocator("Lct_Pos_01");
            gfx::lct::Locator* pos2 = w->m_WindowLayer.findLocator("Lct_Pos_02");
            basePos = pos1->m_WorldPos;
            rowPos = pos2->m_WorldPos;
        } else {
            const math::Vec3& zero = math::Vec3Static::Zero();
            rowPos = zero;
            basePos = zero;
        }
        work->hasLayout = true;
        // FAKE: FAKE_CLOBBER (docs/FAKES.md): keeps rowHeight reading basePos/rowPos from memory as in main.
        FAKE_CLOBBER();
        work->rowHeight = basePos.get_y() - rowPos.get_y();
        work->closeRequests++;
        break;
    }
    case 3: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        math::Vec3& basePos = work->basePos;
        math::Vec3& rowPos = work->rowPos;
        if (!win->m_WindowLayer.m_Parts.empty()) {
            gfx::lct::Locator* pos1 = win->m_WindowLayer.findLocator("Lct_Pos_01");
            gfx::lct::Locator* pos2 = win->m_WindowLayer.findLocator("Lct_Pos_02");
            basePos = pos1->m_WorldPos;
            rowPos = pos2->m_WorldPos;
        } else {
            const math::Vec3& zero = math::Vec3Static::Zero();
            rowPos = zero;
            basePos = zero;
        }
        // FAKE: FAKE_CLOBBER (docs/FAKES.md): keeps rowHeight reading basePos/rowPos from memory as in main.
        FAKE_CLOBBER();
        work->rowHeight = basePos.get_y() - rowPos.get_y();
        SelectWindow* w = g_Manager->m_SelectWindow;
        if (!w->m_WindowLayer.m_Parts.empty()) {
            gfx::ModelAnim* anim = w->m_WindowLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                return;
            }
        }
        if (g_CounterEntries[work->titleEntry].flags & COUNTER_ENTRY_ANIMATING) {
            return;
        }
        const UISelectWindowData* data = work->getWindowData();
        work->cursorPos.x = work->basePos.get_x() + static_cast<f32>(data->offsetX);
        work->cursorPos.y = work->basePos.get_y() - static_cast<f32>(work->cursor - work->top) * work->rowHeight;
        g_Manager->m_SelectWindow->updateRowSelect(work->cursor, -1);
        work->closeRequests++;
        break;
    }
    case 4: {
        SelectWindow* win = g_Manager->m_SelectWindow;
        win->m_Layer.show();
        win->m_Layer.update();
        const UISelectWindowData* data = g_Manager->m_SelectWindow->m_Work->getWindowData();
        if (data->pad_58[0] != 0) {
            if (Explain* explain = g_Manager->m_Explain) {
                explain->m_InRequested = true;
                explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                explain->m_Ending = false;
                explain->m_Shown = true;
                explain->m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
            }
        }
        work->closeRequests++;
        break;
    }
    case 5: {
        s32 prev = work->cursor;
        if (repeat & 0x10) {
            work->cursor -= 6;
        } else if (repeat & 0x20) {
            work->cursor += 6;
        } else if (upRep) {
            work->cursor--;
        } else if (downRep) {
            work->cursor++;
        }
        s32 itemCount = work->itemCount;
        if (work->cursor >= itemCount) {
            if (prev == itemCount - 1) {
                // FAKE: __builtin_expect_with_probability (docs/FAKES.md): keeps wrap-to-top inline at +0x6f4 matching main.
                if (__builtin_expect_with_probability((downTrig || (trig & 0x20)), 1, 0.55)) {
                    work->cursor = 0;
                    work->top = 0;
                } else {
                    work->cursor = prev;
                }
            }
        } else if (work->cursor < 0) {
            if (prev == 0) {
                // FAKE: __builtin_expect_with_probability (docs/FAKES.md): keeps the wrap-to-bottom block inline at +0x690 without inlining getWindowData.
                if (__builtin_expect_with_probability((upTrig || (trig & 0x10)), 1, 0.55)) {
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
                    work->cursor = 0;
                    break;
                }
                work->top = nextTop;
            }
        }
        if (prev != work->cursor) {
            g_Manager->m_SelectWindow->m_Layer.playAnim("Cursor_Finger1_Loop", 0, true, false, false);
            if (upTrig || downTrig) {
                g_Manager->m_SelectWindow->setSeenFlag(prev);
            }
            g_Manager->m_SelectWindow->updateRowSelect(work->cursor, prev);
            snd::se::Play("CmdUI", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        } else if (__builtin_fabsf(static_cast<f32>(work->top) * work->rowHeight - work->scroll) < 2.0f) {
            u32 decideMask = (work->getKindIndex() == 6) ? 0x900u : 0x100u;
            if (pouch::g_PouchData->buttonTrigger & decideMask) {
                u16 itemFlags = work->items[prev].flags;
                g_Manager->m_SelectWindow->playRowAnim(prev, "Push", 1, -1);
                if (itemFlags & ITEM_DISABLED) {
                    snd::se::Play("CmdUI", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                } else {
                    g_Manager->m_SelectWindow->setSelectValue(work->getKindIndex(), work->cursor);
                    if ((pouch::g_PouchData->buttonTrigger & 0x900u) == 0x800u) {
                        work->flags |= WORK_PRESS_Y;
                    }
                    PlaySelectDecideSE();
                    work->closeRequests++;
                }
            } else if ((pouch::g_PouchData->buttonTrigger & 0x200u) && (work->flags & WORK_ADD_ITEM)) {
                snd::se::Play("CmdUI", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                work->flags |= WORK_CANCELLED;
                work->closeRequests++;
            }
        }
        updateScrollAndCursor();
        return;
    }
    case 6: {
        if (!work->allowCancel) {
            s32 kind = work->getKindIndex();
            if (kind != 2 && kind != 0x1c) {
                g_Manager->m_Explain->out(1);
            }
        }
        work->flags |= WORK_DECIDED;
        updateScrollAndCursor();
        work->closeRequests++;
        break;
    }
    case 7: {
        if (work->allowCancel) {
            work->closeRequests = 8;
        }
        updateScrollAndCursor();
        return;
    }
    case 8: {
        CounterEntry* entries = g_CounterEntries;
        for (s32 i = 0; i < work->entryCount; i++) {
            CounterEntry& entry = entries[work->entries[i]];
            if (entry.flags & COUNTER_ENTRY_ACTIVE) {
                entry.state = COUNTER_STATE_CLOSE;
                entry.timer = 0;
            }
        }
        if (pouch::g_PouchData->side == 0) {
            if (g_StatusWork.flags & 0x10) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0x21fu) | 5u;
            } else if (g_StatusWork.flags & 0x1) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0x20fu) | 5u;
            }
            if (g_StatusWork.flags & 0x20) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0x2fu) | 0xau;
            } else if (g_StatusWork.flags & 0x2) {
                g_StatusWork.flags = (g_StatusWork.flags & ~0xfu) | 0xau;
            }
        }
        g_Manager->m_SelectWindow->close();
        work->closeRequests++;
        break;
    }
    case 9: {
        if (g_Manager->m_SelectWindow->m_BuildStep != 1) {
            return;
        }
        if (g_CounterEntries[work->titleEntry].flags & COUNTER_ENTRY_ANIMATING) {
            return;
        }
        if (work->entryCount >= 1) {
            CounterEntry* entries = g_CounterEntries;
            entries[work->titleEntry].flags &= ~1;
            for (s32 i = 1; i < work->entryCount; i++) {
                entries[work->entries[i]].flags &= ~1;
            }
        }
        work->flags |= 0x5000;
        work->closeRequests++;
        break;
    }
    }
}

// 0x7100976c30
void SelectDisp() {}

// 0x7100976c40
void SelectHelpMain() {
    s32 entry = g_Manager->m_SelectWindow->m_Work->helpEntry;
    if (g_CounterEntries[entry].flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    std::string title = g_Manager->m_SelectWindow->getTitle();
    g_Manager->m_SelectWindow->printTitle(title.c_str());
}

// 0x7100976cf0
void HelpMain(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    if (entry->text.empty()) {
        entry->lines = 1;
    } else if (entry->lines > 2) {
        u32 stick = pouch::g_PouchData->stickTrigger;
        if (stick & (1 << 20)) {
            // Up.
            entry->scroll -= 2;
            if (entry->scroll < 0) {
                entry->scroll = 0;
            }
        } else if (stick & (1 << 21)) {
            // Down.
            if ((entry->lines + 1) / 2 - 1 > (entry->scroll + 1) / 2) {
                entry->scroll += 2;
            }
        }
    }
}

// 0x7100976d90
void SetSelectItemHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(static_cast<u16>(work->items[work->cursor].itemId));
    if (item->contentsLabel == nullptr) {
        return;
    }
    entry->text = std::string(item->contentsLabel);
    s32 kind = work->getKindIndex();
    // The kinds 6, 12 and 14-19 show the badge's BP.
    bool showsHands;
    switch (kind) {
        case 6:
        case 12:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
        case 19:
            showsHands = true;
            break;
        default:
            showsHands = false;
            break;
    }
    Explain* explain = g_Manager->m_Explain;
    if (explain != nullptr && !explain->m_Ending) {
        explain->m_NeedBp = item->kind - 0xdu < 6 ? item->needBp : -1;
        explain->m_ShowHands = showsHands;
        explain->m_ShowShine = false;
        explain->setTexts(item, item->contentsLabel, "", "");
        explain->updateTexts();
    }
}

// 0x7100976fd0
void PlaySelectDecideSE() {
    s32 kind = GetSelectWork()->getKindIndex();
    // The partner, level and shop kinds decide with the middle sound.
    switch (kind) {
        default:
            snd::se::Play("", "SE_SYS_Decide_Small", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 0:
        case 1:
        case 5:
        case 6:
        case 21:
        case 24:
        case 26:
        case 27:
            snd::se::Play("", "SE_SYS_Decide_Middle", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
    }
}

// 0x71009770f0
void SelectPartyMain(CounterEntry* entry) {}

// 0x7100977100
void SelectPartyHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const char* help = (work->items[work->cursor].flags & 2) ? "helperr" : "help";
    const char* rank = "lankdown";
    if (work->kind.type == SELECT_VALUE_INT || work->kind.type == SELECT_VALUE_FLOAT ||
        work->kind.type == SELECT_VALUE_STRING) {
        s32 kind = work->getKindIndex();
        rank = kind - 7u <= 1 ? "lankup" : "lankdown";
    }
    static const u16 s_PartnerIds[] = {1, 2, 5, 4, 6, 3, 7};
    static const char* const s_PartnerSuffixes[] = {"_kur", "_nok", "_win", "_yos", "_viv", "_bom", "_chu"};
    pouch::PouchData* pouch = g_PouchData;
    u16 id = static_cast<u16>(work->items[work->cursor].itemId);
    u16 partnerId = s_PartnerIds[id];
    s32 lv = pouch->party[partnerId].lv + 1;
    char text[0x40];
    sprintf(text, "%s_%s_lank%d%s", help, rank, lv, s_PartnerSuffixes[id]);
    entry->text = std::string(text);
    if (work->getKindIndex() == 7) {
        Explain* explain = g_Manager->m_Explain;
        if (explain != nullptr) {
            s32 cursor = work->cursor;
            const char* body = entry->text.c_str();
            bool showShine = !(work->items[cursor].flags & 1);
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

// 0x71009773d0
void SelectMarioMain(CounterEntry* entry) {}

// 0x71009773e0
void SelectMarioHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const SelectWork::Item& row = work->items[work->cursor];
    const char* help = (row.flags & 2) ? ((row.flags & 4) ? "helperr2" : "helperr") : "help";
    const char* fmt = work->getKindIndex() == 10 ? "%s_levelup%s" : "%s_leveldown%s";
    static const char* const s_MarioSuffixes[] = {"_hp", "_fp", "_bp"};
    char text[0x40];
    sprintf(text, fmt, help, s_MarioSuffixes[static_cast<u16>(row.itemId)]);
    entry->text = std::string(text);
    HelpDraw(entry);
}

// 0x71009775a0
void SelectTitleDisp() {
    SelectWork* work = GetSelectWork();
    s32 entry = work->titleEntry;
    if (g_CounterEntries[entry].flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    const char* title;
    switch (work->getKindIndex()) {
    case 20:
        title = "msg_window_title_5";
        break;
    case 21:
    case 22:
    case 23:
        title = "msg_window_title_6";
        break;
    default:
        title = "msg_window_title_6";
        break;
    }
    u16 buf[0x400];
    msg::g_Manager->copyLabelText(buf, sizeof(buf), title, false, false, false);
    nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), buf);
    if (work->getKindIndex() == 20) {
        // Main reads the identity matrix twice here (both guarded loads kept, the values unused).
        static_cast<void>(math::Mtx43::Identity());
        static_cast<void>(math::Mtx43::Identity());
    }
    if (work->itemCount > work->getWindowData()->rowCount && (g_PouchData->vCount & 0x1c) <= 0x13) {
        work->getWindowData();
    }
}

// 0x7100970630
inline bool ClearEquipBadge(pouch::PouchData* data, s32 index) {
    if (data->equipBadges[index] == pouch::ITEM_NULL) {
        return false;
    }
    data->equipBadges[index] = pouch::ITEM_NULL;
    return true;
}

// Whether badge slot `index` holds a badge.
inline bool IsEquipBadge(pouch::PouchData* data, s32 index) {
    return data->equipBadges[index] != pouch::ITEM_NULL;
}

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

void MessageWindow::closeSelector() {
    m_Selector->close();
    m_Selector = nullptr;
}

namespace {

// The message of window `window`, or null.
inline msg::Message* GetWindowMessage(s32 window) {
    return g_MessageWindowManager->m_Windows[window].m_Message.get();
}

}  // namespace

// Puts the speaker of the message back in its stay pose: the battle unit's, or the partner or
// NPC named as the speaker (0x7100977870; GameCube msgSetStayPose).
// 0x7100977870
static void SetStayPose(MessageWindowOwner** owner) {
    // FAKE: (docs/FAKES.md) keeps `owner` in its argument register at the entry.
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

// 0x71009779c0
void SetMessageVoice(s32 window, const char* voice) {
    // FAKE: FAKE_VALUE(idx) after the handle checks keeps `sext(window)` in the entry block so
    // ISel sinks `sxtw` and emits `madd` instead of `smaddl`; `__builtin_expect_with_probability`
    // places the early-return block inline after the handle/voice check (docs/FAKES.md).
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

// 0x7100977c20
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

// The windows' callbacks: a message's, a clearing message's, a selection's, and the release.
static void MessageMain(MessageWindow* window);
static void ClearMain(MessageWindow* window);
static void SelectMain(MessageWindow* window);
static void MessageDelete(MessageWindow* window);

// 0x7100977d50
s32 EntryMessage(const char* label, const void* settings, s16 priority, const void* param) {
    const msg::pm2::WindowParam* winParam = static_cast<const msg::pm2::WindowParam*>(param);
    msg::pm2::PrintValues valuesCopy;
    if (winParam != nullptr) {
        valuesCopy = winParam->values;
    }

    s32 window = EntryMessageWindow(priority);
    if (window < 0) {
        return -1;
    }

    static MessageWindowOwner* s_OwnerSlots[MESSAGE_WINDOW_COUNT] = {};
    MessageWindowOwner** ownerSlot = nullptr;
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++) {
        if (s_OwnerSlots[i] == nullptr) {
            s_OwnerSlots[i] = new MessageWindowOwner();
            std::memset(s_OwnerSlots[i], 0, sizeof(MessageWindowOwner));
            ownerSlot = &s_OwnerSlots[i];
            break;
        }
    }

    MessageWindow& slot = g_MessageWindowManager->m_Windows[window];
    slot.m_Main = MessageMain;
    slot.m_Delete = MessageDelete;
    slot.m_Request = 5;
    slot.m_Flags |= MessageWindow::FLAG_OPEN;
    s32 type = settings != nullptr ? *static_cast<const s32*>(settings) : 0;
    slot.m_Type = type;

    char* labelCopy = static_cast<char*>(mem::g_Manager->Alloc(std::strlen(label) + 1, 0x10, 0));
    std::strcpy(labelCopy, label);

    if (ownerSlot != nullptr && *ownerSlot != nullptr) {
        MessageWindowOwner* owner = *ownerSlot;
        owner->m_Flags = 3;
        owner->m_Label = label;
        owner->m_ContinueTime = pouch::g_PouchData->fieldTime;
        u8* ownerBytes = reinterpret_cast<u8*>(owner);
        *reinterpret_cast<s64*>(ownerBytes + 0x18) = *reinterpret_cast<s64*>(&pouch::g_PouchData->fieldTime);
        *reinterpret_cast<s32*>(ownerBytes + 0xf03c) = 0;
        *reinterpret_cast<s32*>(ownerBytes + 0xf040) = 0;
        *reinterpret_cast<msg::Handle<msg::Message>*>(ownerBytes + 0xf280) = msg::Handle<msg::Message>();
        ownerBytes[0x418] = 0x7f;
        *reinterpret_cast<s32*>(ownerBytes + 0xf25c) = 0;
        *reinterpret_cast<s32*>(ownerBytes + 0xf260) = 25;
        if (type == 1) {
            owner->m_Flags = 0x203;
        }
    }
    if (labelCopy != nullptr) {
        mem::g_Manager->Free(labelCopy);
    }

    slot.m_Owner = ownerSlot;
    if (ownerSlot != nullptr && *ownerSlot != nullptr) {
        *reinterpret_cast<void**>(reinterpret_cast<u8*>(*ownerSlot) + 0xf288) = nullptr;
    }

    if (static_cast<u32>(type) <= 11 && ((1u << type) & 0xfdd) != 0) {
        if ((slot.m_Flags & 4) == 0) {
            slot.m_Width = -280.0f;
            slot.m_Height = 225.0f;
        }
    } else if (type == 1) {
        slot.m_Priority = static_cast<s16>(priority + 10);
    } else {
        slot.m_Main = ClearMain;
        u8* ownerBytes = reinterpret_cast<u8*>(*ownerSlot);
        s16 w = *reinterpret_cast<s16*>(ownerBytes + 0xf270);
        s16 h = *reinterpret_cast<s16*>(ownerBytes + 0xf274);
        slot.m_Width = static_cast<f32>(-w / 2);
        slot.m_Height = static_cast<f32>(h);
        f32* winF = reinterpret_cast<f32*>(&slot);
        winF[0x14 / 4] = static_cast<f32>(w);
        winF[0x18 / 4] = static_cast<f32>(*reinterpret_cast<s8*>(ownerBytes + 0xf26c) * 0x24 + 0x28);
        ownerBytes[0xf26f] = ownerBytes[0xf26d];
        slot.m_Height -= static_cast<f32>(static_cast<s32>(*reinterpret_cast<s8*>(ownerBytes + 0xf26f)) * 31 + 0x3a);
    }

    if (winParam != nullptr) {
        if (winParam->label != nullptr && slot.m_Owner != nullptr && *slot.m_Owner != nullptr) {
            (*slot.m_Owner)->m_Label = winParam->label;
        }

        u32 choices = 0;
        for (s32 i = 0; i < 8; i++) {
            if (winParam->selectable[i]) {
                choices |= (1u << i);
            }
        }

        if (type == 5 || (static_cast<u32>(type) <= 11 && ((1u << type) & 0xfdd) != 0)) {
            slot.m_Main = SelectMain;
            Selector* sel = new Selector(g_Manager);
            sel->setup(label, &valuesCopy.values, choices);
            if (winParam->cursorDefault != 0 && !sel->m_Cells.empty()) {
                s32 c = winParam->cursorDefault;
                if (c < 0) {
                    c = 0;
                }
                s32 maxC = static_cast<s32>(sel->m_Cells.size()) - 1;
                if (c > maxC) {
                    c = maxC;
                }
                sel->m_CursorRow = c;
            }
            if (winParam->cursorDisable != -1) {
                sel->m_DisabledChoice = winParam->cursorDisable;
            }
            if (*reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(winParam) + 0x1a8) != 0) {
                sel->pad_735 = true;
            }
            if (!winParam->closeSE.empty()) {
                sel->m_CloseSE = winParam->closeSE;
            }
            sel->setRowCoins(winParam->coins, choices);
            sel->setRowMonte(winParam->monte, choices);
            sel->m_CellPos = math::Vec3(slot.m_Width, slot.m_Height, 0.0f);
            for (Selector::Cell* cell : sel->m_Cells) {
                cell->m_Pos = sel->m_CellPos;
            }
            sel->pad_6f0 = true;
            sel->pad_6f1 = true;
            sel->pad_6f4 = false;
            sel->m_SkipOpenAnim = false;
            sel->m_Decided = true;
            s32 wait = *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0xa4);
            if (wait < 0) {
                wait = 2;
            }
            sel->m_DecideWait = wait;
            sel->pad_730 = *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0xac);
            sel->pad_700[1] = sel->m_RowCount > 6;
            slot.m_Selector = sel;
        } else {
            msg::MessageParam msgParam = {};
            msgParam.flag = true;
            msgParam.label = label;
            const char* sceneName = "fldScene2d";
            u8* fldBytes = reinterpret_cast<u8*>(g_Wld->m_FldManager);
            if (fldBytes[0x79] != 0 ||
                (*reinterpret_cast<s64*>(*reinterpret_cast<u8**>(fldBytes + 0x20) + 0x80) -
                 *reinterpret_cast<s64*>(*reinterpret_cast<u8**>(fldBytes + 0x20) + 0x78)) /
                        32 >
                    0 ||
                fldBytes[0x1cc] != 0) {
                if (pouch::g_PouchData->gameoverNoCheck == 0) {
                    sceneName = "btlScene2d";
                }
            }
            const msg::UIStyleData* style = msg::g_Manager->getStyleData(label);
            if (style != nullptr && std::strcmp(style->name, "tec") == 0) {
                sceneName = "fade_scene";
            }
            std::vector<gfx::Renderer::Entry>& entries = gfx::g_Manager->m_Renderer->m_Entries;
            for (std::vector<gfx::Renderer::Entry>::iterator it = entries.begin(); it != entries.end(); ++it) {
                if (std::strcmp(it->m_Name, sceneName) == 0) {
                    if (it->m_Obj != nullptr) {
                        msgParam.target = dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
                    }
                    break;
                }
            }
            for (s32 i = 0; i < 8; i++) {
                msgParam.values.values[i] = msg::Value(valuesCopy.values[i]);
            }
            const char* speakerName = reinterpret_cast<const char*>(*ownerSlot) + 0xf210;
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
            msg::Message* msg = new msg::Message(msg::g_Manager, msgParam);
            const char* voice = msg::g_Manager->getVoice(reinterpret_cast<const char*>(msg) + 0x108);
            if (voice != nullptr) {
                u8* msgBytes = reinterpret_cast<u8*>(msg);
                if (std::strcmp(voice, "Enable") == 0) {
                    msgBytes[0x28dd] = 0;
                } else if (std::strcmp(voice, "Disable") == 0) {
                    msgBytes[0x28dd] = 1;
                } else {
                    reinterpret_cast<std::string*>(msgBytes + 0x2890)->assign(voice);
                }
            }
            u8* msgBytes = reinterpret_cast<u8*>(msg);
            msgBytes[0x268c] = 1;
            *reinterpret_cast<s32*>(msgBytes + 0x26e0) = window;
            if (slot.m_Owner != nullptr && *slot.m_Owner != nullptr) {
                *reinterpret_cast<msg::Handle<msg::Message>*>(
                    reinterpret_cast<u8*>(*slot.m_Owner) + 0xf280) = msg::Handle<msg::Message>(msg);
            }
            slot.m_Message = msg::Handle<msg::Message>(msg);
            *reinterpret_cast<msg::Message**>(reinterpret_cast<u8*>(&slot) + 0x78) = msg;
        }
    }

    return window;
}

// 0x7100978c20
static void MessageMain(MessageWindow* window) {
    u16 req = window->m_Request;
    if (req < 1 || req > 11) {
        return;
    }
    MessageWindowOwner** ownerPtr = window->m_Owner;
    MessageWindowOwner* owner = *ownerPtr;
    u8* ownerBytes = reinterpret_cast<u8*>(owner);
    u8* winBytes = reinterpret_cast<u8*>(window);
    auto getCallback = [ownerBytes]() -> void (*)(s32, MessageWindowOwner**) {
        return *reinterpret_cast<void (**)(s32, MessageWindowOwner**)>(ownerBytes + 0xf200);
    };
    auto& ownerPage = *reinterpret_cast<u16*>(ownerBytes + 0x0c);
    auto& ownerOpenState = *reinterpret_cast<u16*>(ownerBytes + 0x0e);
    auto& ownerFadeTime = *reinterpret_cast<s32*>(ownerBytes + 0x20);
    auto& ownerScroll = *reinterpret_cast<s32*>(ownerBytes + 0x28);
    auto& ownerStage = *reinterpret_cast<s32*>(ownerBytes + 0xf03c);
    auto& ownerStageCount = *reinterpret_cast<s32*>(ownerBytes + 0xf040);
    auto* ownerStageVals = reinterpret_cast<s32*>(ownerBytes + 0xf044);
    auto& ownerSpeaker = *reinterpret_cast<msg::Handle<msg::Message>*>(ownerBytes + 0xf280);
    auto& winTargetW = *reinterpret_cast<f32*>(winBytes + 0x14);
    auto& winTargetH = *reinterpret_cast<f32*>(winBytes + 0x18);
    auto& winTime = *reinterpret_cast<s64*>(winBytes + 0x20);

    bool runTailInterp = true;
    auto playMsgSe = []() {
        snd::se::Play("msg", "SFX_MESSAGE_Z1", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
    };

    auto handleMsgState = [&](msg::Message* msg) {
        if (msg->isTextEnd()) {
            if (auto cb = getCallback()) {
                cb(1, ownerPtr);
            }
            window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
            SetStayPose(ownerPtr);
            return;
        }
        if (msg->m_State == msg::Message::STATE_IDLE) {
            window->m_Request = 2;
            window->m_Flags &= ~MessageWindow::FLAG_BUSY;
            SetStayPose(ownerPtr);
            return;
        }
        if (msg->isPageKeyWait()) {
            if (auto cb = getCallback()) {
                cb(2, ownerPtr);
            }
            window->m_Request = 3;
            return;
        }
        if (msg->isKeyWait()) {
            if (auto cb = getCallback()) {
                cb(2, ownerPtr);
            }
        }
        if (msg->m_VoicePlayed) {
            if (auto cb = getCallback()) {
                cb(5, ownerPtr);
            }
            if (msg::Message* spk = ownerSpeaker.get()) {
                if (spk->m_State != 3) {
                    spk->m_State = 0xf;
                }
            }
        }
    };

    switch (req) {
        case 1: {
            msg::Message* msg = ownerSpeaker.get();
            if (msg == nullptr) {
                window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
                SetStayPose(ownerPtr);
                break;
            }
            if (owner->m_Flags & 2) {
                if (auto cb = getCallback()) {
                    cb(0, ownerPtr);
                }
                owner->m_Flags &= ~2u;
            }
            if (ownerOpenState == 1) {
                window->m_Request = 3;
                break;
            }
            if (ownerOpenState == 2) {
                ownerPage++;
                ownerOpenState = 1;
                ownerFadeTime += 100;
                if (auto cb = getCallback()) {
                    cb(3, ownerPtr);
                }
            } else {
                s64 now = g_PouchData->fieldTime;
                s32 elapsed = static_cast<s32>((now - owner->m_ContinueTime) / 1000000);
                if (!(owner->m_Flags & 0x80)) {
                    u32 trig = g_PouchData->buttonTrigger;
                    msg::Message* spk = ownerSpeaker.get();
                    u32 mask = ((owner->m_Flags & 0x200) || (spk != nullptr && spk->m_KeyX)) ? 0x700u : 0x300u;
                    if (trig & mask) {
                        owner->m_Flags |= 4u;
                    }
                }
                s32 mult = ((owner->m_Flags & 0x14) == 4) ? 100 : 1;
                ownerFadeTime += elapsed * mult;
            }
            owner->m_ContinueTime = g_PouchData->fieldTime;
            handleMsgState(msg);
            break;
        }
        case 3: {
            u32 trig = g_PouchData->buttonTrigger;
            u32 hold = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(hid::g_Manager) + 8);
            msg::Message* spk = ownerSpeaker.get();
            bool keyX = (owner->m_Flags & 0x200) || (spk != nullptr && spk->m_KeyX);
            if (!keyX) {
                u32 mask = 0x300u;
                if (!((trig & mask) || (hold & 2))) {
                    break;
                }
                window->m_Request = 1;
                ownerOpenState = 2;
                if (((g_PouchData->buttonTrigger & 0x200u) || (hold & 2)) && !(owner->m_Flags & 0x80)) {
                    owner->m_Flags |= 4u;
                }
                if (g_PouchData->buttonTrigger & 0xc000u) {
                    ownerStageCount--;
                    if (ownerStageCount < 0) {
                        ownerStageCount = 0;
                    } else {
                        window->m_Request = 9;
                        winTime = g_PouchData->fieldTime;
                        playMsgSe();
                        owner->m_Flags |= 0x40u;
                    }
                }
            } else {
                u32 mask = 0x700u;
                if (!((trig & mask) || (hold & 2))) {
                    break;
                }
                window->m_Request = 1;
                ownerOpenState = 2;
                if (((g_PouchData->buttonTrigger & 0x200u) || (hold & 2)) && !(owner->m_Flags & 0x80)) {
                    owner->m_Flags |= 4u;
                }
                if (g_PouchData->buttonTrigger & 0xc000u) {
                    ownerStageCount--;
                    if (ownerStageCount < 0) {
                        ownerStageCount = 0;
                    } else {
                        window->m_Request = 9;
                        winTime = g_PouchData->fieldTime;
                        playMsgSe();
                        owner->m_Flags |= 0x40u;
                    }
                }
            }
            break;
        }
        case 5:
            window->m_Request = 6;
            winTime = g_PouchData->fieldTime;
            // fallthrough
        case 6: {
            window->m_Flags |= MessageWindow::FLAG_BUSY;
            s32 elapsed = static_cast<s32>((g_PouchData->fieldTime - winTime) / 1000000);
            s32 alpha = (elapsed * 255) / 100;
            window->m_Alpha = static_cast<u16>(alpha);
            if (alpha > 255) {
                window->m_Alpha = 255;
                window->m_Request = 1;
                owner->m_ContinueTime = g_PouchData->fieldTime;
                *reinterpret_cast<s64*>(ownerBytes + 0x18) = g_PouchData->fieldTime;
            }
            break;
        }
        case 7:
            window->m_Request = 8;
            winTime = g_PouchData->fieldTime;
            if (msg::Message* msg = window->m_Message.get()) {
                msg->m_OpenRequest = false;
                if (msg->m_State >= 2) {
                    msg->m_State = msg::Message::STATE_CLOSE;
                } else {
                    msg->m_CloseRequest = true;
                    msg->m_StopOnFinish = true;
                    if (window->m_Selector != nullptr) {
                        window->closeSelector();
                    }
                    window->m_Selector = nullptr;
                }
            } else if (window->m_Selector != nullptr) {
                window->closeSelector();
                window->m_Selector = nullptr;
            }
            break;
        case 8:
            if (window->m_Message.get() == nullptr && window->m_Selector == nullptr) {
                if (owner != nullptr) {
                    std::memset(owner, 0, sizeof(MessageWindowOwner));
                }
                *ownerPtr = nullptr;
                window->m_Flags = 0;
                window->m_Owner = nullptr;
                return;
            }
            break;
        case 9: {
            s32 target = ownerStageVals[ownerStage];
            if (ownerScroll < target) {
                break;
            }
            s32 elapsed = static_cast<s32>((g_PouchData->fieldTime - winTime) / 1000000);
            ownerScroll -= static_cast<s32>(elapsed * 0.6f);
            winTime = g_PouchData->fieldTime;
            if (ownerScroll <= target) {
                ownerScroll = target;
                window->m_Request = 11;
            }
            break;
        }
        case 10: {
            s32 target = ownerStageVals[ownerStage];
            if (ownerScroll > target) {
                break;
            }
            s32 elapsed = static_cast<s32>((g_PouchData->fieldTime - winTime) / 1000000);
            ownerScroll += static_cast<s32>(elapsed * 0.6f);
            winTime = g_PouchData->fieldTime;
            if (ownerScroll >= target) {
                ownerScroll = target;
                if (ownerStage == ownerStageCount - 1) {
                    window->m_Request = 3;
                    owner->m_Flags &= ~0x40u;
                } else {
                    window->m_Request = 11;
                }
            }
            break;
        }
        case 11: {
            u32 trig = g_PouchData->buttonTrigger;
            msg::Message* spk = ownerSpeaker.get();
            bool keyX = (owner->m_Flags & 0x200) || (spk != nullptr && spk->m_KeyX);
            if (keyX ? (trig & 0x500u) : (trig & 0x100u)) {
                window->m_Request = 10;
                winTime = g_PouchData->fieldTime;
                ownerStage = (ownerStage < ownerStageCount - 1) ? ownerStage + 1 : ownerStageCount - 1;
                playMsgSe();
            }
            if (g_PouchData->buttonTrigger & 0x200u) {
                window->m_Request = 10;
                winTime = g_PouchData->fieldTime;
                ownerStage = ownerStageCount - 1;
                playMsgSe();
            }
            if (g_PouchData->buttonTrigger & 0xc000u) {
                window->m_Request = 9;
                winTime = g_PouchData->fieldTime;
            }
            break;
        }
        default:
            runTailInterp = false;
            break;
    }

    if (!runTailInterp) {
        return;
    }
    s32 type = window->m_Type;
    if (type < 0 || type > 9 || ((1u << type) & 0x343u) == 0 || window->m_TogeStyle == 0) {
        return;
    }
    math::Vec3 pos;
    if (window->m_TogeStyle & MessageWindow::TOGE_STYLE_2D) {
        pos = window->m_TogePos;
    } else {
        ::g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&pos, window->m_TogePos);
        pos.set_x((pos.get_x() * 0.5f + 0.5f) * 608.0f);
        pos.set_y((pos.get_y() * 0.5f + 0.5f) * 480.0f);
    }
    f32 halfW = winTargetW * 0.5f;
    f32 left;
    if ((1u << type) & 0x341u) {
        left = window->m_Width;
    } else if (type == 1) {
        left = pos.get_x() - halfW;
        window->m_Width = left;
        f32 offY = (window->m_TogeStyle & MessageWindow::TOGE_STYLE_UP) ? -44.0f : 60.0f;
        window->m_Height = pos.get_y() + offY;
    } else {
        return;
    }
    IntplValue(left, left + halfW, window->m_Alpha, 255, 0, false);
    IntplValue(pos.get_y(), window->m_Height + winTargetH * -0.5f, window->m_Alpha, 255, 0, false);
    IntplValue(10.0f, winTargetW, window->m_Alpha, 255, 0, false);
    IntplValue(10.0f, winTargetH, window->m_Alpha, 255, 0, false);
}

// 0x71009797a0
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

// 0x7100979850
static void ClearMain(MessageWindow* window) {
    struct MsgCommand {
        s32 arg0;
        u16 type;
        s16 arg1;
        s16 arg2;
        u16 pad_a;
        u32 time;
        u8 pad_10[0x18 - 0x10];
    };
    static bool s_ClearMsgSePlayed = false;
    s_ClearMsgSePlayed = false;

    MessageWindowOwner** ownerPtr = window->m_Owner;
    MessageWindowOwner* owner = *ownerPtr;
    u8* ownerBytes = reinterpret_cast<u8*>(owner);
    auto getCallback = [ownerBytes]() -> void (*)(s32, MessageWindowOwner**) {
        return *reinterpret_cast<void (**)(s32, MessageWindowOwner**)>(ownerBytes + 0xf200);
    };
    auto& ownerPage = *reinterpret_cast<u16*>(ownerBytes + 0x0c);
    auto& ownerOpenState = *reinterpret_cast<u16*>(ownerBytes + 0x0e);
    auto& ownerCmdIndex = *reinterpret_cast<s32*>(ownerBytes + 0x14);
    auto& ownerFadeTime = *reinterpret_cast<s32*>(ownerBytes + 0x20);
    auto& ownerScrollTarget = *reinterpret_cast<s32*>(ownerBytes + 0x24);
    auto& ownerScroll = *reinterpret_cast<s32*>(ownerBytes + 0x28);
    auto& ownerStageCount = *reinterpret_cast<s32*>(ownerBytes + 0xf040);
    auto* ownerStageVals = reinterpret_cast<s32*>(ownerBytes + 0xf044);
    auto& ownerSpeaker = *reinterpret_cast<msg::Handle<msg::Message>*>(ownerBytes + 0xf280);

    if (owner->m_Flags & 2) {
        if (auto cb = getCallback()) {
            cb(0, ownerPtr);
        }
        owner->m_Flags &= ~2u;
    }

    if (!(ownerBytes[9] & 2)) {
        if (ownerStageCount <= 0x6d && (ownerStageCount == 0 || ownerStageVals[ownerStageCount - 1] != 0)) {
            ownerStageVals[ownerStageCount++] = 0;
        }
    }

    auto checkFastForward = [&]() {
        if (!(owner->m_Flags & 0x80)) {
            u32 trig = g_PouchData->buttonTrigger;
            msg::Message* spk = ownerSpeaker.get();
            u32 mask = ((owner->m_Flags & 0x200) || (spk != nullptr && spk->m_KeyX)) ? 0x700u : 0x300u;
            if (trig & mask) {
                owner->m_Flags |= 4u;
            }
        }
    };

    if (ownerScrollTarget > ownerScroll) {
        s64 elapsedMsec =
            nn::os::ConvertToTimeSpan(nn::os::Tick(g_PouchData->fieldTime - owner->m_ContinueTime)).GetMilliSeconds();
        ownerScroll += static_cast<s32>(static_cast<f32>(elapsedMsec) * 0.36f);
        checkFastForward();
        if ((owner->m_Flags & 0x14) == 4) {
            s64 fastMsec =
                nn::os::ConvertToTimeSpan(nn::os::Tick(g_PouchData->fieldTime - owner->m_ContinueTime)).GetNanoSeconds() /
                1000000;
            ownerScroll += static_cast<s32>(static_cast<f32>(fastMsec) * 0.36f);
        }
        if (ownerScroll > ownerScrollTarget) {
            ownerScroll = ownerScrollTarget;
        }
        owner->m_ContinueTime = g_PouchData->fieldTime;
    } else if (ownerOpenState != 1) {
        if (ownerOpenState == 2) {
            ownerPage++;
            ownerOpenState = 0;
            snd::se::Play("msg", "SE_SYS_Message_Next", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
            ownerFadeTime += 100;
            if (auto cb = getCallback()) {
                cb(3, ownerPtr);
            }
        } else {
            s64 elapsedMsec =
                nn::os::ConvertToTimeSpan(nn::os::Tick(g_PouchData->fieldTime - owner->m_ContinueTime))
                    .GetMilliSeconds();
            checkFastForward();
            ownerFadeTime += ((owner->m_Flags & 0x14) == 4) ? static_cast<s32>(elapsedMsec) * 100
                                                            : static_cast<s32>(elapsedMsec);
        }
        owner->m_ContinueTime = g_PouchData->fieldTime;

        MsgCommand* cmds = reinterpret_cast<MsgCommand*>(ownerBytes + 0x3c);
        for (; ownerCmdIndex < 0xa00; ownerCmdIndex++) {
            const MsgCommand& cmd = cmds[ownerCmdIndex];
            if (cmd.time > static_cast<u32>(ownerFadeTime)) {
                break;
            }
            switch (cmd.type) {
            case 0x0e:
                if (cmd.arg0 != 0) {
                    owner->m_Flags = (owner->m_Flags & ~4u) | 0x80u;
                    ownerFadeTime = static_cast<s32>(cmd.time);
                } else {
                    owner->m_Flags &= ~0x80u;
                }
                break;
            case 0x12:
                ownerBytes[0xf258] = static_cast<u8>(cmd.arg0);
                break;
            case 0x14:
                if (auto cb = getCallback()) {
                    cb(5, ownerPtr);
                }
                if (cmd.arg0 & 0x10) {
                    if (ownerSpeaker.get()->m_State != 1 && !s_ClearMsgSePlayed) {
                        snd::se::Play("msg", "SFX_MESSAGE1_1", snd::Fade(0.0f), 0.0f,
                                      static_cast<f32>(ownerBytes[0xf258]), 0, 0x10001, 0);
                        s_ClearMsgSePlayed = true;
                    }
                } else if (cmd.arg0 & 8) {
                    if (ownerSpeaker.get()->m_State != 3) {
                        ownerSpeaker.get()->m_State = 0xf;
                    }
                    if (ownerSpeaker.get()->m_State != 1 && !s_ClearMsgSePlayed) {
                        snd::se::Play("msg", "SFX_MESSAGE1_1", snd::Fade(0.0f), 0.0f,
                                      static_cast<f32>(ownerBytes[0xf258]), 0, 0x10001, 0);
                        s_ClearMsgSePlayed = true;
                    }
                }
                break;
            case 0x15:
                *reinterpret_cast<s32*>(ownerBytes + 0xf254) = cmd.arg0;
                break;
            case 0x18:
                if (auto cb = getCallback()) {
                    cb(4, ownerPtr);
                }
                break;
            case 0x19:
                ownerScrollTarget -= cmd.arg2;
                ownerFadeTime = static_cast<s32>(cmd.time);
                if (!(ownerBytes[9] & 2)) {
                    if (ownerStageCount <= 0x6d &&
                        (ownerStageCount == 0 || ownerStageVals[ownerStageCount - 1] != ownerScrollTarget)) {
                        ownerStageVals[ownerStageCount++] = ownerScrollTarget;
                    }
                }
                break;
            case 0x1b:
                if (cmd.arg1 == static_cast<s16>(ownerPage)) {
                    ownerOpenState = 1;
                    owner->m_Flags &= ~4u;
                    ownerFadeTime = static_cast<s32>(cmd.time);
                    if (auto cb = getCallback()) {
                        cb(2, ownerPtr);
                    }
                }
                break;
            default:
                if (auto cb = getCallback()) {
                    cb(1, ownerPtr);
                }
                break;
            }
        }
    }

    switch (window->m_Request) {
    case 1: {
        s8 prev = *reinterpret_cast<s8*>(ownerBytes + 0xf26f);
        s8 cur = prev;
        const u8* pouchBytes = reinterpret_cast<const u8*>(g_PouchData);
        u32 repeat = *reinterpret_cast<const u32*>(pouchBytes + 0x4a8c);
        if (!(repeat & 0x40) && !(pouchBytes[0x4ade] & 1)) {
            if ((pouchBytes[0x4a9c] & 0x40) || (pouchBytes[0x4aee] & 1)) {
                if (prev == 0) {
                    cur = 0;
                } else {
                    cur = prev - 1;
                    *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
                }
            } else {
                cur = prev;
                if (!(repeat & 0x80) && !(pouchBytes[0x4ade] & 2)) {
                    if ((pouchBytes[0x4a9c] & 0x80) || (pouchBytes[0x4aee] & 2)) {
                        s8 count = *reinterpret_cast<s8*>(ownerBytes + 0xf26c);
                        if (prev < count - 1) {
                            cur = prev + 1;
                            *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
                        }
                    }
                } else {
                    s8 count = *reinterpret_cast<s8*>(ownerBytes + 0xf26c);
                    if (prev < count - 1) {
                        cur = prev + 1;
                        *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
                    }
                }
            }
        } else {
            cur = prev - 1;
            *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
        }
        s8 count = *reinterpret_cast<s8*>(ownerBytes + 0xf26c);
        if (cur < 0) {
            cur = count - 1;
            *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
        } else if (cur >= count) {
            cur = 0;
            *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cur;
        }
        if (static_cast<u8>(prev) != static_cast<u8>(cur)) {
            snd::se::Play("msg", "SFX_CURSOR_MOVE1", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        }
        u32 trig = g_PouchData->buttonTrigger;
        if (trig & 0x200) {
            s8 cancel = *reinterpret_cast<s8*>(ownerBytes + 0xf26e);
            if (cancel != -1) {
                if (cancel == -2) {
                    *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = -1;
                    window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
                    snd::se::Play("msg", "SFX_CURSOR_CANCEL1", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                } else {
                    *reinterpret_cast<s8*>(ownerBytes + 0xf26f) = cancel;
                    window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
                    snd::se::Play("msg", "SFX_CURSOR_CANCEL1", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                }
            }
        } else if (trig & 0x100) {
            window->m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
            snd::se::Play("msg", "SFX_CURSOR_OK1", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        }
        break;
    }
    case 5:
        window->m_Alpha += 25;
        if (window->m_Alpha >= 256) {
            window->m_Alpha = 255;
            window->m_Request = 1;
        }
        break;
    case 6:
    case 7:
        if (window->m_Alpha == 0) {
            window->m_Request = MessageWindow::REQUEST_CLOSED;
            window->m_Flags &= ~MessageWindow::FLAG_BUSY;
            return;
        }
        s16 nextAlpha = static_cast<s16>(window->m_Alpha - 25);
        window->m_Alpha = nextAlpha < 0 ? 0 : static_cast<u16>(nextAlpha);
        break;
    }

    s8 choice = *reinterpret_cast<s8*>(ownerBytes + 0xf26f);
    f32 targetY = window->m_Height - static_cast<f32>(choice * 31 + 58);
    f32& cursorY = *reinterpret_cast<f32*>(ownerBytes + 0xf278);
    cursorY += (targetY - cursorY) * 0.3f;
}

// 0x710097a210
static void SelectMain(MessageWindow* window) {
    if (window->m_Request == MessageWindow::REQUEST_CLOSED) {
        return;
    }
    if (window->m_Selector == nullptr || window->m_Selector->m_State == 4) {
        window->m_Request = MessageWindow::REQUEST_CLOSED;
        window->m_Flags &= ~MessageWindow::FLAG_BUSY;
    }
}

// 0x710097a250
void AddMessage(const void* reserved, s32 window, const void* param) {
    (void)reserved;
    MessageWindowManager* manager = g_MessageWindowManager;
    // The slot's address is formed before the manager's test (one `sxtw` of the index).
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
        msgParam.flag = true;
        msgParam.label = winParam->label;
        // Each value is copied into a temporary, which is then assigned.
        for (s32 i = 0; i < 8; i++) {
            msg::Value value(winParam->values.values[i]);
            msgParam.values[i] = value;
        }
        // The message, through a copy of the window's handle.
        msg::Handle<msg::Message> handle = slot.m_Message;
        handle->addText(msgParam);
    }
}

// 0x710097a730
void ContinueMessage(s32 window) {
    MessageWindowManager* manager = g_MessageWindowManager;
    // The slot's address is formed before the manager's test (one `sxtw` of the index for every use).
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

// 0x710097a7f0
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

// 0x710097aae0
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

// 0x710097ad00
void InitMessageWindows() {
    InitMessageWindowsImpl();
}

// 0x710097ae30
void ReInitMessageWindows() {
    if (g_MessageWindowManager == nullptr) {
        InitMessageWindowsImpl();
    }
#pragma clang loop unroll(full)
    for (MessageWindow& window : g_MessageWindowManager->m_Windows) {
        // clearAll's fields, with both handles reset() field by field (index, serial, type).
        window.m_Request = MessageWindow::REQUEST_NONE;
        window.m_Flags = 0;
        window.m_Priority = 0;
        window.m_Alpha = 0;
        window.m_Type = 0;
        window.m_Width = 0.0f;
        window.m_Height = 0.0f;
        window.m_Reserved14 = 0;
        window.m_Time = 0;
        window.m_Reserved20 = 0;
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

// 0x710097b3b0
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

// 0x710097b500
void UpdateMessageWindows() {
    MessageWindowManager* manager = g_MessageWindowManager;
    for (MessageWindow& window : manager->m_Windows) {
        if ((window.m_Flags & MessageWindow::FLAG_OPEN) && window.m_Main != nullptr) {
            window.m_Main(&window);
        }
    }
}

// 0x710097b620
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

// 0x710097b848
Selector::Cell::Cell(Selector* selector)
    : m_Node(nullptr),
      m_Index(-1),
      m_Pos(),
      pad_80(),
      m_Enabled(true),
      pad_84(true),
      m_CanX(false),
      pad_88(0) {
    // Assigned in the body: addRow's inlined copy stores it last (str x19, [x20, #8] before the
    // node's allocation), not paired with the vtable.
    m_Selector = selector;
}

Selector::Cell::~Cell() {
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
}

// 0x710097bb50
Selector::Selector(Manager* manager)
    : Item(manager),
      m_State(0),
      m_Wait(0),
      pad_6c8(0),
      pad_6cc(0),
      pad_6d0(0),
      pad_6f0(false),
      pad_6f1(false),
      m_Decided(false),
      pad_6f3(0),
      pad_6f4(false),
      m_DefaultChoice(-1),
      m_Cursor(0),
      pad_700{1, 1},
      m_ShowsExplain(false),
      m_SkipOpenAnim(false),
      m_Choices(0xffffffffu),
      m_RowCount(0),
      m_CursorRow(0),
      m_DecideWait(0),
      pad_730(0),
      pad_734(false),
      pad_735(false),
      m_CloseSE(""),
      m_DecideSE(""),
      m_CancelSE(""),
      m_Node(nullptr) {
    pad_6c8 = 999;
    pad_6cc = 500;
    pad_6d0 = 90;
    m_Node = g_SceneNodes->addNode("Selector");
    m_Layer.setup("Wdw_Select_Talk", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_CursorFinger.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.attach("Lct_IO", &m_Layer, math::Vec3());
}

// 0x710097c054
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

bool Selector::prepare() { return true; }

// 0x710097c404
bool Selector::isButtonAnimEnd(s32 row) {
    std::string lct = std::string("Lct_Btn") + std::to_string(row + 1);
    return m_Layer.isPartAnimEnd(lct.c_str(), 0);
}

// 0x710097c60c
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

// 0x710097c7f0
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
            writer->CalcStringRect(&rect, reinterpret_cast<const u16*>(row.m_Text), row.m_Length);
            s32 rowWidth = static_cast<s32>(rect.right - rect.left);
            // The default row has the cursor's room too.
            if (i == m_DefaultChoice) {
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

// Prints the number `value` on the text locator `ui` of a button, in the style of the buttons'
// numbers (0x710097caec; name invented).
// 0x710097caec
// Copies `writer` to advance a temporary cursor across `length` chars of `text` and syncs back.
__attribute__((always_inline)) inline void PrintTextWriter(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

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

// 0x710097cca8
void Selector::update() {
    if (m_Window.m_Parts.empty() && m_Window.isLoaded()) {
        m_Window.build();
    }
    if (m_Layer.m_Parts.empty() && m_Layer.isLoaded()) {
        m_Layer.build();
        m_Layer.hide();
    }
    if (m_CursorFinger.m_Parts.empty() && m_CursorFinger.isLoaded()) {
        m_CursorFinger.build();
        m_CursorFinger.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        m_CursorFinger.hide();
    }

    if (!m_Decided || pad_6f3 != 0) {
        m_Window.update();
        m_CursorFinger.update();
        if (m_Decided) {
            s32& wait = m_DecideWait;
            if (--wait >= 0) {
                if (wait != 0) {
                    return;
                }
                pad_734 = true;
            }
            if (pad_700[1] != 0) {
                s32 col = m_CursorRow / pad_6c8;
                s32 row = m_CursorRow % pad_6c8;
                s32 x = col * -pad_6cc;
                s32 y = row > 3 ? static_cast<s32>(pad_6d0) * (row - 3) : 0;
                for (size_t i = 0; i < m_Cells.size(); ++i) {
                    s32 c = static_cast<s32>(i) / pad_6c8;
                    s32 r = static_cast<s32>(i) % pad_6c8;
                    *reinterpret_cast<float32x4_t*>(reinterpret_cast<u8*>(m_Cells[i]) + 0x70) =
                        math::Vec3(static_cast<f32>(x + c * pad_6cc),
                                   static_cast<f32>(y - r * static_cast<s32>(pad_6d0)), 0.0f)
                            ._v;
                    *(reinterpret_cast<u8*>(m_Cells[i]) + 0x80) = (static_cast<s32>(i) == m_CursorRow);
                }
            } else {
                for (size_t i = 0; i < m_Cells.size(); ++i) {
                    s32 c = static_cast<s32>(i) / pad_6c8;
                    s32 r = static_cast<s32>(i) % pad_6c8;
                    *reinterpret_cast<float32x4_t*>(reinterpret_cast<u8*>(m_Cells[i]) + 0x70) =
                        math::Vec3(static_cast<f32>(c * pad_6cc),
                                   static_cast<f32>(-r * static_cast<s32>(pad_6d0)), 0.0f)
                            ._v;
                    *(reinterpret_cast<u8*>(m_Cells[i]) + 0x80) = (static_cast<s32>(i) == m_CursorRow);
                }
            }
            for (Cell* cell : m_Cells) {
                s32& cellState = *reinterpret_cast<s32*>(reinterpret_cast<u8*>(cell) + 0x88);
                bool cellSelected = *(reinterpret_cast<u8*>(cell) + 0x80) != 0;
                Selector* parent = *reinterpret_cast<Selector**>(reinterpret_cast<u8*>(cell) + 0x8);
                if (cellState == 0) {
                    if (cellSelected && cell->m_Enabled && parent->pad_6f0) {
                        cellState = 1;
                    }
                } else if (cellState == 1) {
                    cellState = 2;
                }
                if (parent->m_State != 4 && cell->m_Enabled && parent->pad_6f0 && parent->m_ShowsExplain &&
                    cellSelected) {
                    Explain* explain = ui::g_Manager->m_Explain;
                    if (!cell->m_Texts[1].empty()) {
                        if (explain != nullptr) {
                            explain->m_NeedBp = -1;
                            explain->m_ShowHands = false;
                            explain->m_ShowShine = false;
                            explain->setTexts(nullptr, cell->m_Texts[1].c_str(), "", "");
                            explain->updateTexts();
                            explain->m_InRequested = true;
                            explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
                            explain->m_Ending = true;
                            explain->m_Shown = true;
                        }
                    } else if (explain != nullptr) {
                        explain->out(1);
                    }
                }
            }
        }
    } else if (!m_Layer.m_Parts.empty() && !m_CursorFinger.m_Parts.empty() && !m_Window.m_Parts.empty()) {
        std::string anim = "Wdw_Select_Talk_Type_" + getButtonSize() + std::to_string(m_RowCount);
        if (!m_Layer.m_Model->m_Obj->m_AnimSet->hasAnime(anim.c_str())) {
            anim = "Wdw_Select_Talk_Type_L6";
        }
        m_Layer.playAnim(anim.c_str(), 0, false, false, false);
        m_Layer.refresh();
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
            std::string btnName = "Lct_Btn" + std::to_string(i + 1);
            BindModel* btnModel = m_Layer.findPartModel(btnName.c_str());
            if (btnModel == nullptr) {
                continue;
            }
            playButtonAnim(i, (i == m_CursorRow && m_DecideWait < 1)
                                  ? "Btn_Select_Talk_Select"
                                  : "Btn_Select_Talk_Default",
                           0);
            const char* viewAnim = m_Rows[i].m_Coins > 0
                                       ? "Btn_Select_Talk_View_Coin"
                                       : (m_Rows[i].m_Monte > 0 ? "Btn_Select_Talk_View_Monte"
                                                                : "Btn_Select_Talk_View_Default");
            if (i == m_DefaultChoice) {
                viewAnim = "Btn_Select_Talk_View_B";
            }
            playButtonAnim(i, viewAnim, 1);
            playButtonAnim(i, ("Btn_Select_Talk_Size_" + getButtonSize()).c_str(), 2);
            if (i < m_RowCount) {
                if (strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_ex") == 0 &&
                    i != m_DefaultChoice) {
                    playButtonAnim(i, "Btn_Select_Talk_View_Exchange", 3);
                    if (UI* monteUI = m_Layer.findUI(btnName.c_str(), "Txt_Monte")) {
                        SetButtonNumber(monteUI, m_Rows[i].m_Monte);
                    }
                    if (UI* coinUI = m_Layer.findUI(btnName.c_str(), "Txt_Coin")) {
                        SetButtonNumber(coinUI, m_Rows[i].m_Coins);
                    }
                } else {
                    bool hasCost = m_Rows[i].m_Coins > 0 || m_Rows[i].m_Monte > 0;
                    std::string size = getButtonSize();
                    const char* txtNode = "Txt_";
                    if (size == "L") {
                        txtNode = hasCost ? "Txt_L_Coin" : (m_DefaultChoice == i ? "Txt_L_Key" : "Txt_L");
                    } else if (size == "M") {
                        txtNode = hasCost ? "Txt_M_Coin" : "Txt_M";
                    } else if (hasCost) {
                        txtNode = "Txt_S_Coin";
                    }
                    if (UI* txtUI = m_Layer.findUI(btnName.c_str(), txtNode)) {
                        msg::TextWriter* writer = txtUI->m_TextPane.get()->m_Writer.get();
                        writer->resetCursor();
                        writer->StartPrint();
                        msg::SetTextStyle(writer, m_Label.c_str());
                        nn::font::TextWriterBase<u16> printer(*writer);
                        printer.PrintImpl(reinterpret_cast<const u16*>(m_Rows[i].m_Text), m_Rows[i].m_Length, 0,
                                          nullptr, nullptr);
                        writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
                        writer->EndPrint();
                    }
                    s32 cost = m_Rows[i].m_Coins > 0 ? m_Rows[i].m_Coins : m_Rows[i].m_Monte;
                    if (cost > 0) {
                        if (UI* costUI = m_Layer.findUI(btnName.c_str(), "Txt_2_")) {
                            SetButtonNumber(costUI, cost);
                        }
                    }
                }
            } else {
                btnModel->m_Visible = false;
            }
        }
        pad_6f3 = 1;
        m_Window.update();
        m_CursorFinger.update();
        if (!m_Decided) {
            return;
        }
    }

    if (!pad_6f0 || !pad_6f1) {
        return;
    }
    if (m_Wait > 0) {
        m_Wait--;
    } else {
        switch (m_State) {
            case 0:
                updateCursor();
                if (msg::g_Manager->pad_53[0] != 0) {
                    // TODO: reset pad repeat state
                }
                break;
            case 1:
                waitButtonsAnimEnd();
                break;
            case 2:
                m_Wait = 10;
                startOut();
                m_State++;
                break;
            case 3:
                m_State = 4;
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

// FAKE: a file-local copy of Layer::show(). Inlined in this unit before its optimisation, the
// "was it shown" test stays one branch after the loop, as in main; Layer::show() itself is only
// inlined at link time, after jump threading has duplicated the call for the no-model path
// (Selector::updateCursor).
static inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
}

// Whether both pads of `pair` are held, and whether pad `pad` repeats this frame (read from the
// pad manager on each use).
static inline bool IsPadPairHeld(u32 pair) {
    return (hid::g_Manager->m_PadHold & pair) == pair;
}
static inline bool IsPadRepeated(u32 pad) {
    return (hid::g_Manager->m_PadRepeat & pad) != 0;
}

// 0x710097def4
void Selector::updateCursor() {
    if (pad_6f4) {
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

    if (pad_730 - 1 >= 0) {
        pad_730--;
    }

    if (!pad_6f3) {
        return;
    }

    if (!m_Window.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_Window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }

    if (!m_CursorFinger.m_Parts.empty()) {
        if (pad_734) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Select", 0);
            pad_734 = false;
        }
        bool shown = m_CursorFinger.isShown();
        ShowLayer(m_CursorFinger);
        if (!shown) {
            m_CursorFinger.update();
        }
    }

    s32 prev = m_CursorRow;
    s32 rowsPerCol = pad_6c8;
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
        pad_730 = 0;
        snd::se::Play("CmdUI", "SE_SYS_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
    }

    if (pad_730 > 0) {
        return;
    }

    u32 trigger = hid::g_Manager->m_PadTrigger;
    if (trigger & hid::PAD_A) {
        if (static_cast<size_t>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            if (m_DisabledChoice == getRowChoice(m_CursorRow)) {
                snd::se::Play("CmdUI", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                return;
            }
            playDecideSE(m_CursorRow == m_DefaultChoice);
            s32 cursor = m_CursorRow;
            pad_6f4 = true;
            m_Cursor = cursor;
            m_State = 1;
            return;
        }
    }
    if (trigger & hid::PAD_X) {
        if (static_cast<size_t>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled &&
            m_Cells[m_CursorRow]->m_CanX) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            playDecideSE(m_CursorRow == m_DefaultChoice);
            s32 cursor = m_CursorRow;
            pad_6f4 = true;
            pad_6f6 = true;
            m_Cursor = cursor;
            m_State = 1;
            return;
        }
    }
    if (m_NoDefault) {
        if (pad_735 ? (trigger & (hid::PAD_B | hid::PAD_MINUS | hid::PAD_PLUS)) != 0 : (trigger & hid::PAD_B) != 0) {
            playCancelSE();
            if (m_DefaultChoice >= 0) {
                if (m_CursorRow != m_DefaultChoice) {
                    playButtonAnim(m_CursorRow, "Btn_Select_Talk_Default", 0);
                }
                m_CursorRow = m_DefaultChoice;
                playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            }
            m_Cursor = m_DefaultChoice;
            pad_6f4 = true;
            m_State = 1;
        }
    }
}

// 0x710097e440
void Selector::waitButtonsAnimEnd() {
    for (s32 row = 0; row < ROW_COUNT; row++) {
        if (!isButtonAnimEnd(row)) {
            return;
        }
    }
    m_State++;
}

// 0x710097e84c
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

// 0x710097eb80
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
    reader.Set(reinterpret_cast<const uint16_t*>(text));
    bool done = false;
    while (!done) {
        s32 c = reader.Next();
        switch (c) {
        case 0:
        case u'\n':
            done = true;
            break;
        case 0xe: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            const void* data = reader.GetCurrentPos();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == 1 && type == 7) {
                const u16* params = static_cast<const u16*>(data);
                // Read before the buffer is cleared: main loads it ahead of the sixteen stp.
                s32 paramLength = params[0] >> 1;
                char buf[0x100] = {};
                nn::util::ConvertStringUtf16NativeToUtf8(buf, sizeof(buf), params + 1, paramLength);
                cell->m_Texts[1] = buf;
                // Leaves the loop directly: with the flag, LICM hoists &m_Texts[1] into a register.
                goto end;
            }
            break;
        }
        case 0xf:
            reader.Next();
            reader.Next();
            break;
        }
    }
end:
    // emplace_back: the end < capacity test (b.hs) as in main.
    m_Cells.emplace_back(cell);
    m_RowCount++;
    return cell;
}

// 0x710097f79c
void Selector::setup(const char* label, const msg::pm2::InsertValues* values, u32 choices) {
    m_Label = label;
    m_Choices = choices;
    char16_t buffer[0x400];
    const char16_t* text = reinterpret_cast<const char16_t*>(msg::g_Manager->getText(label));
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

// 0x710097f8e8
const char16_t* Selector::readRow(const char16_t* text) {
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(reinterpret_cast<const uint16_t*>(text));
    for (;;) {
        s32 c = reader.Next();
        switch (c) {
        case 0:
        case u'\n':
            return static_cast<const char16_t*>(reader.GetCurrentPos());
        case 0xe: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            const void* data = reader.GetCurrentPos();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == 1 && type == 0xd) {
                const s32* params = static_cast<const s32*>(data);
                if (!m_Cells.empty()) {
                    s32 row = std::max(params[0], 0);
                    s32 maxRow = static_cast<s32>(m_Cells.size());
                    m_CursorRow = row < maxRow ? row : maxRow - 1;
                }
                s32 choice = params[1];
                m_NoDefault = choice >= 0;
                s32 index = choice;
                if (choice >= 0) {
                    index = -1;
                    for (s32 i = 0; i <= choice; i++) {
                        if (m_Choices & (1u << i)) {
                            index++;
                        }
                    }
                }
                m_DefaultChoice = index;
            }
            break;
        }
        case 0xf:
            reader.Next();
            reader.Next();
            break;
        }
    }
}

void Selector::close() {
    if (m_ShowsExplain && g_Manager->m_Explain != nullptr) {
        g_Manager->m_Explain->out(1);
    }
    for (Cell* cell : m_Cells) {
        delete cell;
    }
    m_Cells.clear();
    pad_6f0 = false;
    pad_6f1 = false;
    m_Decided = false;
    pad_6f4 = false;
    m_RowCount = 0;
    m_Destroy = true;
}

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

void Selector::startOut() {
    if (!m_CloseSE.empty()) {
        snd::se::Play("", m_CloseSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_CursorFinger.hide();
    m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
    for (Cell* cell : m_Cells) {
        cell->m_Texts[1] = "";
    }
}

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

void Selector::playCancelSE() {
    if (!m_CancelSE.empty()) {
        snd::se::Play("CmdUI", m_CancelSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("CmdUI", "SE_SYS_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

}  // namespace hud
}  // namespace ui
