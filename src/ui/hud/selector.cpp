// The HUD's level-up and counter helpers and the selector (ui::hud::Selector).

#include "ui/hud/selector.h"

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
#include "ui/hud/select_window.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace gor_Irai {
extern __attribute__((visibility("hidden"))) s32 g_Wrk00;
}  // namespace gor_Irai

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
    return wld::fld::data::GetItemIndex(name.c_str());
}

}  // namespace

// The counter windows' state (0x7102604880 tells whether g_CounterEntries is set up), the
// counter the window natives open (0x7102604840), and the frames before the next coin sound
// (0x7102604850; GC coinwin_se_wait).
extern bool g_CounterReady;
extern CounterWork g_CounterWork;
extern s32 g_CounterSEWait;
// What a counter window is (0x7100ef2d00).
extern const CounterDesc s_CounterDesc;

}  // namespace hud
}  // namespace ui

namespace msg {
namespace pm2 {

extern char g_HelpText[0xa00];

// 0x71009702a0
// FAKE: noinline (docs/FAKES.md): keeps ThinLTO from inlining or inferring constant return.
__attribute__((noinline)) s32 SelectCore(bool first, s32* window, s32* result, const void* reserved,
                                           const char* label, s32 cursor, const WindowParam* param,
                                           const math::Vec3* pos) {
    if (first) {
        u16 text[0x400];
        const char* ownerLabel;
        if ((reinterpret_cast<uintptr_t>(reserved) & 1) == 0) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            ownerLabel = label;
            label = g_HelpText;
        } else {
            ownerLabel = "DIRECT";
        }
        WindowParam* mutableParam = const_cast<WindowParam*>(param);
        mutableParam->label = ownerLabel;
        mutableParam->reserved0 = 5;
        mutableParam->reserved1 = cursor;
        WindowParam copy = *param;
        *window = ui::hud::EntryMessage(label, nullptr, 0x14, &copy);
        ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[*window];
        if (static_cast<u32>(win.m_Type) <= 10 && ((1u << win.m_Type) & 0x7dd) != 0) {
            win.m_Width = pos->get_x();
            win.m_Height = pos->get_y();
        } else if (win.m_Type == 5) {
            win.m_Width = pos->get_x();
            win.m_Height = pos->get_y();
            ui::hud::Selector* sel = win.m_Selector;
            *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(sel) + 0x710) =
                math::Vec3(pos->get_x(), pos->get_y(), pos->get_z());
            for (ui::hud::Selector::Cell* cell : sel->m_Cells) {
                *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(cell) + 0x70) =
                    *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(sel) + 0x710);
            }
        }
        (*win.m_Owner)->m_Label = ownerLabel;
    }
    ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[*window];
    if ((win.m_Flags & ui::hud::MessageWindow::FLAG_BUSY) != 0) {
        return 0;
    }
    if (win.m_Owner == nullptr || *win.m_Owner == nullptr) {
        return 0;
    }
    *result = win.m_Selector->getChoice();
    if ((win.m_Flags & ui::hud::MessageWindow::FLAG_OPEN) != 0) {
        delete win.m_Owner;
        win.m_Owner = nullptr;
        win.m_Flags = 0;
    }
    return 2;
}

}  // namespace pm2
}  // namespace msg

namespace ui {
namespace hud {

// 0x7100970770
void OpenItemSelectWindow(const s32* items, std::string addItem) {
    SelectValue kind;
    kind.type = SELECT_VALUE_LIST;
    kind.value.list = items;
    OpenSelectWindow(kind, FindSelectItem(addItem), 1, false, false);
}

// 0x7100970860
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from ItemSelectIndex_Create/CreateDiscard.
__attribute__((noinline)) void OpenItemSelectIndexWindow(void** work, s32 type, std::string addItem) {
    s32 item = FindSelectItem(addItem);
    SelectValue kind;
    if (type == SELECT_VALUE_NULL) {
        kind.type = SELECT_VALUE_NULL;
        kind.value.i = 0;
    } else {
        kind.type = SELECT_VALUE_INT;
        kind.value.i = type;
    }
    *work = OpenSelectWindow(kind, item, 1, false, false);
}

// 0x7100970980
bool RunItemSelectWindow(bool create, void** work, const s32* items, s32* item, s32* cursor, std::string title) {
    if (create) {
        SelectValue kind;
        kind.type = SELECT_VALUE_LIST;
        kind.value.list = items;
        *work = OpenSelectWindow(kind, FindSelectItem(title), 1, true, false);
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
        *item = select->items[select->cursor].itemId;
        if (*item == 0) {
            return false;
        }
    }
    *cursor = GetSelectWork()->cursor;
    // FIXME: main returns 2.
    return true;
}

// 0x7100970b10
bool RunSelectWindow(bool create, void** work, s32 type, s32* index, std::string* label, bool restoreCursor) {
    SelectWork* select;
    if (create) {
        SelectValue kind;
        if (type == SELECT_VALUE_NULL) {
            kind.type = SELECT_VALUE_NULL;
            kind.value.i = 0;
        } else {
            kind.type = SELECT_VALUE_INT;
            kind.value.i = type;
        }
        select = OpenSelectWindow(kind, 0, 1, true, restoreCursor);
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
    if (state == 0) {
        return false;
    }
    if (state != -1) {
        // TODO: for an item row (results[1] a non-zero number, kinds other than 20, 21 and
        // 24) the label is the item's name from the item table; kind 24 keeps the label as it is.
    }
    if (results[1].type == SELECT_VALUE_STRING) {
        label->assign(results[1].value.string);
    }
    if (results[1].type == SELECT_VALUE_INT && *index != -1) {
        *index = results[1].value.i;
    }
    // FIXME: main returns 2.
    return true;
}

// 0x7100970de0
bool RunOpenedSelectWindow(bool create, void** work, s32* index, std::string* label) {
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
    if (state == 0) {
        return false;
    }
    if (state != -1) {
        s32 value = 0;
        if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
            results[1].type == SELECT_VALUE_STRING) {
            value = results[1].value.i;
        } else if (results[1].type == SELECT_VALUE_FLOAT) {
            value = results[1].value.f;
        }
        if (value != 0) {
            s32 kind = GetSelectWork()->getKindIndex();
            if (kind == 20 || kind == 21) {
                const char* str = nullptr;
                if (results[1].type == SELECT_VALUE_INT || results[1].type == SELECT_VALUE_LIST ||
                    results[1].type == SELECT_VALUE_STRING) {
                    str = results[1].value.string;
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
    if (results[1].type == SELECT_VALUE_INT && *index != -1) {
        *index = results[1].value.i;
    }
    // FIXME: main returns 2.
    return true;
}

// 0x71009710d0
void OpenCounter(s32 kind, CounterWork** work) {
    CounterEntry* entry = g_CounterEntries;
    g_CounterWork.entry = 0;
    if (g_CounterReady) {
        // The first free entry.
        while (g_CounterWork.entry < COUNTER_ENTRY_COUNT && (entry->flags & COUNTER_ENTRY_ACTIVE)) {
            g_CounterWork.entry++;
            entry++;
        }
    }
    g_CounterWork.kind = kind;
    entry->timer = 0;
    entry->alpha = 0;
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = 0;
    entry->rect[0] = s_CounterDesc.rect[0];
    entry->rect[1] = s_CounterDesc.rect[1];
    entry->rect[2] = s_CounterDesc.rect[2];
    entry->rect[3] = s_CounterDesc.rect[3];
    entry->desc = &s_CounterDesc;
    entry->param0 = nullptr;
    entry->param = 0;
    g_CounterWork.frame = 0;
    switch (kind) {
    case COUNTER_COIN:
        g_CounterWork.value = pouch::g_PouchData->coin;
        break;
    case COUNTER_SHINE:
        g_CounterWork.value = pouch::g_PouchData->superCoin;
        break;
    case COUNTER_STAR_PIECE:
        g_CounterWork.value = pouch::g_PouchData->starPiece;
        break;
    }
    CounterEntry& opened = g_CounterEntries[g_CounterWork.entry];
    if (opened.flags & COUNTER_ENTRY_ACTIVE) {
        opened.param0 = &g_CounterWork;
        opened.state = COUNTER_STATE_OPEN;
        opened.timer = 0;
        opened.param = 0;
        opened.text.clear();
    }
    *work = &g_CounterWork;
}

// 0x7100971260
void CounterDisp(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    CounterWork* work = static_cast<CounterWork*>(entry->param0);
    s32 target;
    switch (work->kind) {
    case COUNTER_STAR_PIECE:
        target = pouch::g_PouchData->starPiece;
        break;
    case COUNTER_SHINE:
        target = pouch::g_PouchData->superCoin;
        break;
    case COUNTER_COIN:
        target = pouch::g_PouchData->coin;
        break;
    }
    s32 diff = target - work->value;
    if (diff != 0) {
        s32 step = work->value < target ? 1 : -1;
        if (diff + 9u > 18) {
            step = diff / 10;
        }
        u32 frame = work->frame;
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
            g_CounterSEWait--;
            return;
        }
    }
    if (g_CounterSEWait > 0) {
        g_CounterSEWait--;
    }
}

// 0x71009715c0
void CounterMain() {
    if (!g_CounterReady) {
        return;
    }
    static s32 s_Frames = pouch::g_PouchData->statusBlinkTime * 8 / 60;
    for (s32 i = 0; i < (g_CounterReady ? COUNTER_ENTRY_COUNT : 0); i++) {
        CounterEntry& entry = g_CounterEntries[i];
        if (!(entry.flags & COUNTER_ENTRY_ACTIVE)) {
            continue;
        }
        entry.flags |= COUNTER_ENTRY_ANIMATING;
        switch (entry.desc->openStyle) {
        case 2:
            // At once.
            if (entry.state == COUNTER_STATE_CLOSE) {
                entry.offset = 0.0f;
                entry.flags &= ~COUNTER_ENTRY_SHOWN;
                entry.state = 0;
                entry.alpha = 0xff;
                entry.scale = 1.0f;
                if (entry.flags & COUNTER_ENTRY_CLOSING) {
                    entry.flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                }
            } else if (entry.state == COUNTER_STATE_OPEN) {
                entry.offset = 0.0f;
                entry.flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry.state = 0;
                entry.alpha = 0xff;
                entry.scale = 1.0f;
            } else {
                entry.flags &= ~COUNTER_ENTRY_ANIMATING;
            }
            break;
        case 1:
            // Fades.
            if (entry.state == COUNTER_STATE_CLOSE) {
                entry.scale = 1.0f;
                entry.offset = 0.0f;
                entry.alpha = IntplValue(255.0f, 0.0f, 0xd, entry.timer++, s_Frames, false);
                if (entry.timer > s_Frames) {
                    entry.flags &= ~COUNTER_ENTRY_SHOWN;
                    entry.state = 0;
                    if (entry.flags & COUNTER_ENTRY_CLOSING) {
                        entry.flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
            } else if (entry.state == COUNTER_STATE_OPEN) {
                entry.offset = 0.0f;
                entry.flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry.scale = IntplValue(0.0f, 1.0f, 0xd, entry.timer, s_Frames, false);
                entry.alpha = IntplValue(0.0f, 255.0f, 0xd, entry.timer++, s_Frames, false);
                if (entry.timer > s_Frames) {
                    entry.state = 0;
                }
            } else {
                entry.flags &= ~COUNTER_ENTRY_ANIMATING;
            }
            break;
        case 0:
            // Slides.
            if (entry.state == COUNTER_STATE_CLOSE) {
                entry.offset = IntplValue(0.0f, 30.0f, 0xd, entry.timer, s_Frames, false);
                entry.scale = IntplValue(1.0f, 0.0f, 0xd, entry.timer++, s_Frames, false);
                entry.alpha = 0xff;
                if (entry.timer > s_Frames) {
                    entry.flags &= ~COUNTER_ENTRY_SHOWN;
                    entry.state = 0;
                    if (entry.flags & COUNTER_ENTRY_CLOSING) {
                        entry.flags &= ~(COUNTER_ENTRY_ACTIVE | COUNTER_ENTRY_SHOWN);
                    }
                }
            } else if (entry.state == COUNTER_STATE_OPEN) {
                entry.flags |= COUNTER_ENTRY_SHOWN | COUNTER_ENTRY_ANIMATING;
                entry.offset = IntplValue(30.0f, 0.0f, 0xd, entry.timer, s_Frames, false);
                entry.scale = IntplValue(0.0f, 1.0f, 0xd, entry.timer++, s_Frames, false);
                entry.alpha = 0xff;
                if (entry.timer > s_Frames) {
                    entry.state = 0;
                }
            } else {
                entry.flags &= ~COUNTER_ENTRY_ANIMATING;
            }
            break;
        }
        if (entry.desc->main != nullptr) {
            entry.desc->main(&entry);
        }
        if (entry.flags & COUNTER_ENTRY_SHOWN) {
            // TODO: the window's matrix: a rotation about axis 'z' by entry.offset (math::Mtx43
            // SetRotateAxis), then the scale; the GameCube draw it fed is gone.
            if (entry.desc->disp != nullptr) {
                entry.desc->disp(&entry);
            }
        }
    }
}

// 0x71009719b0
void HelpDraw(CounterEntry* entry) {
    const char* text = entry->text.c_str();
    if (strcmp(text, "msg_lottery_number") == 0) {
        char buffer[0x400];
        // FIXME: main reads the s16 at 0x48c8 of the pouch (the lottery's number).
        sprintf(buffer, text, pouch::g_PouchData->lottery.first);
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
    if (entry->scroll == 0 || entry->scroll + 2 == entry->lines) {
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

// 0x7100971d10
SelectWork* OpenSelectWindow(const SelectValue& kind, s32 arg1, s32 arg2, bool arg3, bool restoreCursor) {
    // TODO: 13 KB (GC winMgrSelectEntry). Makes the work, opens the list, title and help
    // counter entries, and fills the rows by kind: the key items, the items, the badges, the
    // shops' goods (GOR_SHOP_PRICE_PARAM, JON_SHOP_PRICE_PARAM, JON_SHOP_PRICE_MAX), the
    // partners to rank up or down, the stats to raise or lower, Charlieton's tables
    // (badge_bottakuru_table, badge_bottakuru100_table, badge_bottakuru_dou_table) and the
    // informant's lists (GSWF_IRI_COMP_%02d, GSW_IRI_NUM), sorting them with SelectCompType,
    // SelectCompStarPiece or SelectCompBteresa; `arg1` is the item listed first.
    return nullptr;
}

// 0x7100974fe0
s32 SelectCompType(const void* a, const void* b) {
    const SelectWork::Item* itemA = static_cast<const SelectWork::Item*>(a);
    const SelectWork::Item* itemB = static_cast<const SelectWork::Item*>(b);
    if (wld::fld::data::GetItemData(itemA->itemId)->kindOrder > wld::fld::data::GetItemData(itemB->itemId)->kindOrder) {
        return 1;
    }
    if (wld::fld::data::GetItemData(itemA->itemId)->kindOrder < wld::fld::data::GetItemData(itemB->itemId)->kindOrder) {
        return -1;
    }
    return 0;
}

// 0x71009750f0
s32 SelectCompStarPiece(const void* a, const void* b) {
    const SelectWork::Item* itemA = static_cast<const SelectWork::Item*>(a);
    const SelectWork::Item* itemB = static_cast<const SelectWork::Item*>(b);
    const wld::fld::item::ItemData* dataA = wld::fld::data::GetItemData(itemA->itemId);
    const wld::fld::item::ItemData* dataB = wld::fld::data::GetItemData(itemB->itemId);
    if (dataA->starPiecePrice > dataB->starPiecePrice) {
        return 1;
    }
    if (dataA->starPiecePrice < dataB->starPiecePrice) {
        return -1;
    }
    if (dataA->kindOrder > dataB->kindOrder) {
        return 1;
    }
    if (dataA->kindOrder < dataB->kindOrder) {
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

// 0x71009752f0
// FAKE: noinline (docs/FAKES.md): GetSelectResult is a 1.5 KB stub; main does not inline it
// into RunSelectWindow or RunOpenedSelectWindow.
__attribute__((noinline)) s32 GetSelectResult(void* work, SelectValue* results) {
    (void)work;
    SelectWork* select = GetSelectWork();
    if (!(select->flags & WORK_DECIDED)) {
        return 0;
    }
    if (select->flags & WORK_CANCELLED) {
        return -1;
    }
    s32 kind = select->getKindIndex();
    if (kind < 7 || kind > 27) {
        return 1;
    }
    const SelectWork::Item& row = select->items[select->cursor];
    u16 itemId = static_cast<u16>(row.itemId);
    static const u16 s_PartyIds[7] = {1, 2, 5, 4, 6, 3, 7};
    static const char* const s_StatNames[3] = {"HP", "FP", "BP"};
    static const s32 s_StatSteps[3] = {5, 5, 3};
    static const char* const s_LuigiTitles[8] = {
        "gor_luigi_title_0000", "gor_luigi_title_0001", "gor_luigi_title_0002", "gor_luigi_title_0003",
        "gor_luigi_title_0004", "gor_luigi_title_0005", "gor_luigi_title_0006", "gor_luigi_title_0007",
    };
    static const char* const s_LuigiCodes[8] = {
        "gor_luigi_talk_0000", "gor_luigi_talk_0001", "gor_luigi_talk_0002", "gor_luigi_talk_0003",
        "gor_luigi_talk_0004", "gor_luigi_talk_0005", "gor_luigi_talk_0006", "gor_luigi_talk_0007",
    };

    switch (kind) {
    case 7:
    case 8:
    case 9: {
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = s_PartyIds[itemId];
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
        results[3].type = SELECT_VALUE_STRING;
        results[3].value.string = name;
        break;
    }
    case 10: {
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = s_StatNames[itemId];
        results[5].type = SELECT_VALUE_INT;
        results[5].value.i = g_PouchData->maxHpBase;
        results[6].type = SELECT_VALUE_INT;
        results[6].value.i = g_PouchData->maxFpBase;
        results[7].type = SELECT_VALUE_INT;
        results[7].value.i = g_PouchData->maxBp;
        SelectValue& target = results[5 + itemId];
        if (target.type == SELECT_VALUE_INT) {
            target.value.i += s_StatSteps[itemId];
        } else if (target.type == SELECT_VALUE_FLOAT) {
            target.value.f += static_cast<f32>(s_StatSteps[itemId]);
        }
        break;
    }
    case 11: {
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[3].type = SELECT_VALUE_STRING;
        results[3].value.string = s_StatNames[itemId];
        SelectValue& target = results[5 + itemId];
        if (target.type == SELECT_VALUE_INT) {
            target.value.i -= s_StatSteps[itemId];
        } else if (target.type == SELECT_VALUE_FLOAT) {
            target.value.f -= static_cast<f32>(s_StatSteps[itemId]);
        }
        break;
    }
    case 12: {
        const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemId);
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = data->labelName;
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = data->price;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = data->needBp;
        break;
    }
    case 13: {
        const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemId);
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = data->labelName;
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = data->tradePrice;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = data->needBp;
        break;
    }
    case 14: {
        const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemId);
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = data->labelName;
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = data->starPiecePrice;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = data->needBp;
        break;
    }
    case 16: {
        const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemId);
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = data->labelName;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = data->needBp;
        break;
    }
    case 20: {
        johoya::Entry& entry = johoya::g_Data.m_Entries[itemId];
        std::sprintf(johoya::g_Data.m_Label, "%s_%04d", johoya::g_Data.m_Prefix, entry.m_No);
        johoya::g_Data.m_Index = itemId;
        results[1].type = SELECT_VALUE_STRING;
        results[1].value.string = johoya::g_Data.m_Label;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = s_LuigiTitles[entry.m_No];
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = 0;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i =
            johoya::GetFlag(johoya::g_Data.m_ReadFlags + johoya::FLAGS_PERFECT, entry.m_No) ? 0 : entry.m_Cost;
        break;
    }
    case 21: {
        johoya::Entry& entry = johoya::g_Data.m_Entries[itemId];
        std::sprintf(johoya::g_Data.m_Label, "%s_%04d", johoya::g_Data.m_Prefix, entry.m_No);
        johoya::g_Data.m_Index = itemId;
        results[1].type = SELECT_VALUE_STRING;
        results[1].value.string = johoya::g_Data.m_Label;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = entry.m_Title;
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = entry.m_Kind;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i =
            johoya::GetFlag(johoya::g_Data.m_ReadFlags + johoya::FLAGS_LUIGI, entry.m_No) ? 0 : 1;
        break;
    }
    case 22:
    case 23:
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        break;
    case 24:
        johoya::g_Data.m_Index = itemId;
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = s_LuigiTitles[itemId];
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = 0;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = msg::GetReadFlag(s_LuigiCodes[itemId]) ? 0 : 1;
        break;
    case 25:
        break;
    case 26:
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        gor_Irai::g_Wrk00 = itemId;
        break;
    case 27:
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        break;
    default: {
        const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemId);
        results[1].type = SELECT_VALUE_INT;
        results[1].value.i = itemId;
        results[2].type = SELECT_VALUE_STRING;
        results[2].value.string = data->labelName;
        results[3].type = SELECT_VALUE_INT;
        results[3].value.i = row.value;
        results[4].type = SELECT_VALUE_INT;
        results[4].value.i = data->needBp;
        break;
    }
    }
    return 1;
}

// 0x71009758f0
void SelectMain() {
    // TODO: 4.9 KB (GC select_main). Opens the window with "SE_SYS_Window_Item_Open" and its
    // In animations, then each frame: moves the cursor with "SE_SYS_Menu_Cursor" and the
    // finger cursor (Cursor_Finger1_Loop, Lct_Pos_01/02), scrolls the list, decides with
    // PlaySelectDecideSE ("Push") or refuses a greyed row with "SE_SYS_NG", cancels with
    // "SE_SYS_Menu_Cancel", and shows the help in the explanation window (Wdw_Explain_In).
}

// 0x7100976c30
void SelectDisp() {}

// 0x7100976c40
void SelectHelpMain() {
    if (g_CounterEntries[g_Manager->m_SelectWindow->m_Work->helpEntry].flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    g_Manager->m_SelectWindow->printTitle(g_Manager->m_SelectWindow->getTitle().c_str());
}

// 0x7100976cf0
void HelpMain(CounterEntry* entry) {
    if (entry->flags & COUNTER_ENTRY_ANIMATING) {
        return;
    }
    if (entry->text.empty()) {
        entry->lines = 1;
        return;
    }
    if (entry->lines <= 2) {
        return;
    }
    u32 stick = pouch::g_PouchData->stickTrigger;
    if (stick & (1 << 20)) {
        // Up.
        entry->scroll = entry->scroll > 1 ? entry->scroll - 2 : 0;
    } else if (stick & (1 << 21)) {
        // Down.
        if ((entry->scroll + 1) / 2 < (entry->lines + 1) / 2 - 1) {
            entry->scroll += 2;
        }
    }
}

// 0x7100976d90
void SetSelectItemHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(work->items[work->cursor].itemId);
    if (item->contentsLabel == nullptr) {
        return;
    }
    entry->text = item->contentsLabel;
    s32 kind = work->getKindIndex();
    // The kinds 6, 12-19 show the badge's BP.
    bool showsHands = kind - 6u < 14 && ((0x3f41 >> (kind - 6)) & 1);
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
    if (static_cast<u32>(kind) <= 0x1b && ((1u << kind) & 0xd200063)) {
        snd::se::Play("", "SE_SYS_Decide_Middle", snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("", "SE_SYS_Decide_Small", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

// 0x71009770f0
void SelectPartyMain(CounterEntry* entry) {}

// 0x7100977100
void SelectPartyHelp(CounterEntry* entry) {
    SelectWork* work = GetSelectWork();
    const SelectWork::Item& row = work->items[work->cursor];
    const char* help = (row.flags & 2) ? "helperr" : "help";
    s32 kind = work->getKindIndex();
    const char* rank = kind - 7u <= 1 ? "lankup" : "lankdown";
    char text[0x40];
    // TODO: the partner's id comes from the table at 0x7100d18382 by row.itemId and its message
    // suffix from the relative-offset table at 0x7100d48940.
    sprintf(text, "%s_%s_lank%d%s", help, rank, 0, "");
    entry->text = text;
    // TODO: kind 7 also sets the help of the window's selected row; then HelpDraw shows it.
    HelpDraw(entry);
}

// 0x71009773d0
void SelectMarioMain(CounterEntry* entry) {}

// 0x71009773e0
void SelectMarioHelp(CounterEntry* entry) {
    // TODO: 440 bytes. The text is "%s_levelup%s" or "%s_leveldown%s" with "help", "helperr" or
    // "helperr2" and the stat's suffix, by the row's flags; then HelpDraw shows it.
    HelpDraw(entry);
}

// 0x71009775a0
void SelectTitleDisp() {
    SelectWork* work = GetSelectWork();
    if (g_CounterEntries[work->titleEntry].flags & COUNTER_ENTRY_ANIMATING) {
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
    nn::util::ConvertStringUtf16NativeToUtf8(msg::pm2::g_HelpText, sizeof(msg::pm2::g_HelpText), buf);
    if (work->getKindIndex() == 20) {
        static const nn::util::MatrixRowMajor4x3f s_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    }
    if (work->itemCount > work->getWindowData()->rowCount && (g_PouchData->vCount & 0x1c) <= 0x13) {
        work->getWindowData();
    }
}

// 0x7100970630
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear) {
    pouch::PouchData* pouch = g_PouchData;
    pouch->maxHpBase = hp;
    pouch->maxFpBase = fp;
    pouch->maxBp = bp;
    pouch->reviseMarioParam();
    pouch->hp = pouch->maxHp;
    pouch->fp = pouch->maxFp;
    if (pouch->unallocatedBp < 0) {
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (g_PouchData->equipBadges[i] != pouch::ITEM_NULL) {
                std::string& badge = g_PouchData->equipBadges[i];
                if (badge != pouch::ITEM_NULL) {
                    badge = pouch::ITEM_NULL;
                }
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
    chr->changeAnime(data->m_StayPose, 0.0f, 0, false, false);
}

// 0x71009779c0
void SetMessageVoice(s32 window, const char* voice) {
    if (g_MessageWindowManager == nullptr) {
        return;
    }
    msg::Message* message = GetWindowMessage(window);
    if (message == nullptr || voice == nullptr) {
        return;
    }
    message->setVoice(voice);
    // A voice named, not switched, turns the voice back on.
    std::string name(voice);
    if (!name.empty() && name != "Enable" && name != "Disable") {
        GetWindowMessage(window)->m_VoiceDisabled = false;
    }
}

// 0x7100977c20
void SetMessageTalkPose(s32 window, const char* talk, const char* stay) {
    if (g_MessageWindowManager == nullptr) {
        return;
    }
    MessageWindow& slot = g_MessageWindowManager->m_Windows[window];
    msg::Message* message = slot.m_Message.get();
    if (message == nullptr || slot.m_Owner == nullptr) {
        return;
    }
    MessageWindowOwner* data = *slot.m_Owner;
    strncpy(data->m_TalkPose, talk, sizeof(data->m_TalkPose));
    data->m_TalkPose[sizeof(data->m_TalkPose) - 1] = '\0';
    strncpy(data->m_StayPose, stay, sizeof(data->m_StayPose));
    data->m_StayPose[sizeof(data->m_StayPose) - 1] = '\0';
    slot.m_Message.get()->setChrAnime(data->m_TalkPose, data->m_StayPose);
}

// The windows' callbacks: a message's, a clearing message's, a selection's, and the release.
static void MessageMain(MessageWindow* window);
static void ClearMain(MessageWindow* window);
static void SelectMain(MessageWindow* window);
static void MessageDelete(MessageWindow* window);

// 0x7100977d50
s32 EntryMessage(const char* label, const void* settings, s16 priority, const void* param) {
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
    slot.m_Owner = ownerSlot;

    if (ownerSlot != nullptr && *ownerSlot != nullptr) {
        MessageWindowOwner* owner = *ownerSlot;
        owner->m_Flags = 3;
        owner->m_Label = label;
        owner->m_ContinueTime = pouch::g_PouchData->fieldTime;
        u8* ownerBytes = reinterpret_cast<u8*>(owner);
        *reinterpret_cast<s32*>(ownerBytes + 0xf03c) = 0;
        *reinterpret_cast<s32*>(ownerBytes + 0xf040) = 0;
        *reinterpret_cast<msg::Handle<msg::Message>*>(ownerBytes + 0xf280) = msg::Handle<msg::Message>();
        if (type == 1) {
            owner->m_Flags = 0x203;
        }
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
    }

    if (param != nullptr) {
        const msg::pm2::WindowParam* winParam = static_cast<const msg::pm2::WindowParam*>(param);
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
            sel->setup(label, &winParam->values.values, choices);
            sel->m_CursorRow = winParam->cursorDefault;
            sel->m_DisabledChoice = winParam->cursorDisable;
            sel->m_CloseSE = winParam->closeSE;
            sel->setRowCoins(winParam->coins, choices);
            sel->setRowMonte(winParam->monte, choices);
            slot.m_Selector = sel;
        } else {
            msg::MessageParam msgParam;
            msgParam.label = label;
            msgParam.values = winParam->values.values;
            msg::Message* msg = new msg::Message(msg::g_Manager, msgParam);
            if (slot.m_Owner != nullptr && *slot.m_Owner != nullptr) {
                *reinterpret_cast<msg::Handle<msg::Message>*>(
                    reinterpret_cast<u8*>(*slot.m_Owner) + 0xf280) = msg::Handle<msg::Message>(msg);
            }
            slot.m_Message = msg::Handle<msg::Message>(msg);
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
        // TODO: main also sets the byte after the message's close request.
        message->close();
    }
    if (window->m_Selector != nullptr) {
        window->closeSelector();
    }
}

// 0x7100979850
static void ClearMain(MessageWindow* window) {
    // TODO: 2496 bytes (GameCube msgWindow_Clear_Main). The window of a message that waits for
    // the key before it clears: "SE_SYS_Message_Next" or "SFX_MESSAGE1_1" on the key,
    // "SFX_CURSOR_MOVE1", "SFX_CURSOR_OK1" and "SFX_CURSOR_CANCEL1" for its choices.
    (void)window;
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
    if (manager == nullptr) {
        return;
    }
    MessageWindow& slot = manager->m_Windows[window];
    if (slot.m_Owner == nullptr) {
        return;
    }
    (*slot.m_Owner)->m_ContinueTime = pouch::g_PouchData->fieldTime;
    slot.m_Request = MessageWindow::REQUEST_CONTINUE;
    slot.m_Flags |= MessageWindow::FLAG_BUSY;
    const msg::pm2::WindowParam* winParam = static_cast<const msg::pm2::WindowParam*>(param);
    if (winParam->label != nullptr) {
        msg::MessageParam msgParam = {};
        msgParam.label = winParam->label;
        msgParam.values = winParam->values.values;
        msgParam.flag = true;
        if (msg::Message* message = slot.m_Message.get()) {
            message->addText(msgParam);
        }
    }
}

// 0x710097a730
void ContinueMessage(s32 window) {
    MessageWindowManager* manager = g_MessageWindowManager;
    if (manager == nullptr) {
        return;
    }
    MessageWindow& slot = manager->m_Windows[window];
    if (slot.m_Owner == nullptr) {
        return;
    }
    slot.m_Request = MessageWindow::REQUEST_CONTINUE;
    slot.m_Flags |= MessageWindow::FLAG_BUSY;
    (*slot.m_Owner)->m_ContinueTime = pouch::g_PouchData->fieldTime;
    msg::Message* message = slot.m_Message.get();
    if (message != nullptr && message->m_State == msg::Message::STATE_IDLE) {
        message->m_State = msg::Message::STATE_PRINT;
    }
}

// 0x710097a7f0
void CloseMessage(const char* msg) {
    MessageWindowManager* manager = g_MessageWindowManager;
    if (manager == nullptr) {
        return;
    }
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++) {
        MessageWindow& slot = g_MessageWindowManager->m_Windows[i];
        if (slot.m_Flags == 0 || slot.m_Request == MessageWindow::REQUEST_NONE) {
            continue;
        }
        MessageWindowOwner** owner = slot.m_Owner;
        if (owner == nullptr || (*owner)->m_Label == nullptr || strcmp((*owner)->m_Label, msg) != 0) {
            continue;
        }
        slot.m_Request = MessageWindow::REQUEST_FORCE_CLOSE;
        SetStayPose(owner);
    }
}

// 0x710097aae0
bool IsMessageClosed(const char* msg) {
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++) {
        MessageWindow& slot = g_MessageWindowManager->m_Windows[i];
        if (slot.m_Flags == 0 || slot.m_Request == MessageWindow::REQUEST_NONE) {
            continue;
        }
        MessageWindowOwner** owner = slot.m_Owner;
        if (owner != nullptr && (*owner)->m_Label != nullptr && strcmp((*owner)->m_Label, msg) == 0) {
            return false;
        }
    }
    return true;
}

// 0x710097ad00
void InitMessageWindows() {
    MessageWindowManager* manager = new MessageWindowManager;
    g_MessageWindowManager = manager;
    for (MessageWindow& window : manager->m_Windows) {
        window.m_Flags = 0;
        window.m_Owner = nullptr;
        window.m_Selector = nullptr;
    }
}

// 0x710097ae30
void ReInitMessageWindows() {
    if (g_MessageWindowManager == nullptr) {
        InitMessageWindows();
    }
    for (MessageWindow& window : g_MessageWindowManager->m_Windows) {
        window.clear();
    }
}

// 0x710097b3b0
s32 EntryMessageWindow(s16 priority) {
    for (s32 i = 0; i < MESSAGE_WINDOW_COUNT; i++) {
        MessageWindow& window = g_MessageWindowManager->m_Windows[i];
        if (window.m_Flags & MessageWindow::FLAG_OPEN) {
            continue;
        }
        window.clear();
        window.m_Priority = priority;
        window.m_Flags = MessageWindow::FLAG_OPEN;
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
Selector::Cell::~Cell() {
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
}

// 0x710097bb50
Selector::Selector(Manager* manager) : Item(manager) {
    m_State = 0;
    m_Wait = 0;
    m_RowCount = 0;
    m_Choices = 0;
    m_Cursor = 0;
    m_CursorRow = 0;
    m_DefaultChoice = 0;
    pad_6f0 = false;
    pad_6f1 = false;
    m_Decided = false;
    pad_6f4 = false;
    m_ShowsExplain = false;
    m_Node = g_SceneNodes->addNode("Selector");
    m_Layer.setup("Wdw_Select_Talk", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_CursorFinger.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.attach("Lct_IO", &m_Layer);
}

// 0x710097c054
Selector::~Selector() {
    m_Window.finalize();
    m_Layer.finalize();
    m_CursorFinger.finalize();
    g_SceneNodes->removeNode(m_Node);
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
        msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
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
                if (strcmp(style, "select_s") == 0 || strcmp(style, "select_ex") == 0 ||
                    strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_m") == 0) {
                    rowWidth += 130;
                } else if (strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_l") == 0) {
                    rowWidth += 160;
                }
                if (row.m_Coins > 99 || row.m_Monte > 99) {
                    wide = true;
                }
            }
            if (rowWidth > width) {
                width = rowWidth;
            }
        }
    }
    const char* style = msg::g_Manager->getStyleData(m_Label.c_str())->name;
    if (strcmp(style, "select_l") == 0) {
        if (width > 480) {
            return "L";
        }
        return "S";
    }
    bool medium = strcmp(msg::g_Manager->getStyleData(m_Label.c_str())->name, "select_m") == 0;
    return (medium && (width > 320 || wide)) ? "M" : "S";
}

namespace {

// Prints the number `value` on the text locator `ui` of a button, in the style of the buttons'
// numbers (0x710097caec; name invented).
// 0x710097caec
void SetButtonNumber(UI* ui, s32 value) {
    msg::pm2::InsertValues values;
    values.values[0] = value;
    char16_t text[0x200];
    s32 length = msg::pm2::ExpandText(values, text, 0x200, "Btn_Select_Talk_00");
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, "Btn_Select_Talk_00");
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

}  // namespace

// 0x710097cca8
void Selector::update() {
    // TODO: about 3 KB before the steps: once the layouts are loaded, builds them, picks the
    // buttons' size (getButtonSize: Txt_S/Txt_M/Txt_L and their _Coin and _Key nodes), prints
    // each row and its coins or Monte (SetButtonNumber on Txt_Coin and Txt_Monte), plays the
    // buttons' Select/Default and View animations ("Btn_Select_Talk_View_Coin", "_Monte",
    // "_Default", "_B", "_Exchange" for select_ex), opens the window ("Wdw_Common_In") and, with
    // m_ShowsExplain, the explanation window ("Wdw_Explain_In"). pad_6f0 and pad_6f1 are set
    // there.
    if (!pad_6f0 || !pad_6f1) {
        return;
    }
    if (m_Wait > 0) {
        m_Wait--;
    } else {
        switch (m_State) {
            case 0:
                updateCursor();
                // TODO: a debug setting of msg::g_Manager (the byte after
                // m_DebugHideDemoBalloon) resets a pad's repeat state here.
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

// 0x710097def4
void Selector::updateCursor() {
    if (pad_6f4) {
        return;
    }

    u32 hold = hid::g_Manager->m_PadHold;
    u32 repeat = hid::g_Manager->m_PadRepeat;

    bool dpadLR = (hold & (hid::PAD_LEFT | hid::PAD_LS_RIGHT)) != (hid::PAD_LEFT | hid::PAD_LS_RIGHT);
    bool stickLR = (hold & (hid::PAD_RIGHT | hid::PAD_LS_LEFT)) != (hid::PAD_RIGHT | hid::PAD_LS_LEFT);
    bool left = (dpadLR && (repeat & hid::PAD_LEFT) != 0) || (stickLR && (repeat & hid::PAD_LS_LEFT) != 0);
    bool right = (stickLR && (repeat & hid::PAD_RIGHT) != 0) || (dpadLR && (repeat & hid::PAD_LS_RIGHT) != 0);

    bool dpadUD = (hold & (hid::PAD_UP | hid::PAD_LS_DOWN)) != (hid::PAD_UP | hid::PAD_LS_DOWN);
    bool stickUD = (hold & (hid::PAD_DOWN | hid::PAD_LS_UP)) != (hid::PAD_DOWN | hid::PAD_LS_UP);
    bool up = (dpadUD && (repeat & hid::PAD_UP) != 0) || (stickUD && (repeat & hid::PAD_LS_UP) != 0);
    bool down = (stickUD && (repeat & hid::PAD_DOWN) != 0) || (dpadUD && (repeat & hid::PAD_LS_DOWN) != 0);

    if (pad_730 - 1 >= 0) {
        pad_730--;
    }

    if (!pad_6f3) {
        return;
    }

    if (!m_Window.isPartAnimEnd(nullptr, 0)) {
        return;
    }

    if (!m_CursorFinger.m_Parts.empty()) {
        if (pad_734) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Select", 0);
            pad_734 = false;
        }
        m_CursorFinger.show();
    }

    s32 prev = m_CursorRow;
    s32 rowsPerCol = pad_6c8;
    if (up && (prev % rowsPerCol) > 0) {
        m_CursorRow = prev - 1;
    }
    s32 last = static_cast<s32>(m_Cells.size()) - 1;
    if (down) {
        s32 maxInCol = rowsPerCol - 1;
        if (last < maxInCol) {
            maxInCol = last;
        }
        if ((m_CursorRow % rowsPerCol) < maxInCol) {
            m_CursorRow++;
        }
    }
    if (left && m_CursorRow - rowsPerCol >= 0) {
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
        if (static_cast<u32>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            if (m_DisabledChoice == getRowChoice(m_CursorRow)) {
                snd::se::Play("CmdUI", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                return;
            }
            playDecideSE(m_CursorRow == m_DefaultChoice);
            pad_6f4 = true;
            m_Cursor = m_CursorRow;
            m_State = 1;
            return;
        }
    }
    if (trigger & hid::PAD_X) {
        if (static_cast<u32>(m_CursorRow) < m_Cells.size() && m_Cells[m_CursorRow]->m_Enabled &&
            m_Cells[m_CursorRow]->m_CanX) {
            playButtonAnim(m_CursorRow, "Btn_Select_Talk_Push", 0);
            playDecideSE(m_CursorRow == m_DefaultChoice);
            pad_6f4 = true;
            pad_6f6 = true;
            m_Cursor = m_CursorRow;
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
    Cell* cell = new Cell;
    cell->m_Index = m_RowCount;
    // TODO: the cell's node and layouts (about 800 bytes) are not drafted.
    m_Cells.push_back(cell);
    m_RowCount++;
    return cell;
}

// 0x710097f79c
void Selector::setup(const char* label, const msg::pm2::InsertValues* values, u32 choices) {
    m_Label = label;
    m_Choices = choices;
    char16_t buffer[0x400];
    const char16_t* text;
    s32 length;
    if (values == nullptr) {
        text = reinterpret_cast<const char16_t*>(msg::g_Manager->getText(label));
        length = msg::g_Manager->getTextSize(label) >> 1;
    } else {
        length = msg::pm2::ExpandText(*values, buffer, 0x400, label);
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
        if (c == 0 || c == u'\n') {
            break;
        }
        if (c == 0xe) {
            u16 group = reader.Next();
            u16 type = reader.Next();
            u16 size = reader.Next();
            const void* data = reader.GetCurrentPos();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == 1 && type == 0xd) {
                const s32* params = static_cast<const s32*>(data);
                if (!m_Cells.empty()) {
                    s32 row = std::max(params[0], 0);
                    s32 maxRow = static_cast<s32>(m_Cells.size()) - 1;
                    m_CursorRow = row < maxRow ? row : maxRow;
                }
                s32 choice = params[1];
                m_NoDefault = choice >= 0;
                if (choice >= 0) {
                    s32 index = -1;
                    for (s32 i = 0; i <= choice; i++) {
                        if (m_Choices & (1u << i)) {
                            index++;
                        }
                    }
                    m_DefaultChoice = index;
                }
            }
        } else if (c == 0xf) {
            reader.Next();
            reader.Next();
        }
    }
    return static_cast<const char16_t*>(reader.GetCurrentPos());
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
