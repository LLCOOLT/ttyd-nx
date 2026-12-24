// The script namespace `muj_10`, and the code that belongs to it: the "skip" prompt of cut scenes
// (ui::hud::Skip), the news sellers' data (johoya) and the badge shops' stock (badgeshop).

#include <stdio.h>
#include <string.h>
#include <algorithm>

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/manager.h"
#include "math/random.h"
#include "math/vector.h"
#include "msg/text_writer.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_StringUtil.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "script/game.h"
#include "script/johoya.h"
#include "snd/fnd/string_find.h"
#include "sys/qqsort.h"
#include "ui/hud/items.h"
#include "ui/layer.h"
#include "ui/ui.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/nannpc.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"

// Kept (possibly original): hidden visibility: the game reaches these directly, as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace pouch {
// The numbers of the story events by name (src/pouch/script.cpp).
extern HIDDEN snd::fnd::StringFind<s32> s_GswEventTable;
}  // namespace pouch

namespace {

/** The number of the story event called `name`, which must exist. */
inline s32 GetEventNo(const char* name) {
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    return *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted, pouch::s_GswEventTable.m_Count,
                                                hash, name, 0))
                ->m_Data;
}

/** The index of the item called `name` in the item table, or -1. */
inline s32 GetItemIndex(const char* name) {
    typedef snd::fnd::StringFind<const wld::fld::item::ItemData> Table;
    const Table& table = wld::fld::data::g_ItemFind;
    if (table.m_Sorted == nullptr) {
        return -1;
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return -1;
    }
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

/** The milliseconds of os ticks `ticks`. */
inline s32 TicksToMsec(s64 ticks) {
    nn::os::Tick tick = {static_cast<int64_t>(ticks)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

/**
 * The first item of the shop `shop` of data_ui.elf's shop table, and the number of its items in `count`;
 * null and 0 without the table.
 */
inline const wld::fld::data::UIShopData* FindShop(const char* shop, s32* count) {
    wld::res::ResElf* elf = ::g_Wld->m_UiData.getAs<wld::res::ResElf>();
    *count = 0;
    if (elf->m_File == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIShopData* first =
        static_cast<const wld::fld::data::UIShopData*>(elf->getSymbol("wld::fld::data::s_UIShopData"));
    if (first == nullptr) {
        return nullptr;
    }
    while (first->shop == nullptr || strcmp(first->shop, shop) != 0) {
        first++;
    }
    s32 n = 0;
    for (const wld::fld::data::UIShopData* item = first;
         item->shop == nullptr || (strcmp(item->shop, "END") != 0 && strcmp(item->shop, first->shop) == 0);
         item++) {
        n++;
    }
    *count = n;
    return first;
}

/** The same search as FindShop, giving the count and the first item through `items`. */
inline s32 FindShopCount(const char* shop, const wld::fld::data::UIShopData** items) {
    wld::res::ResElf* elf = ::g_Wld->m_UiData.getAs<wld::res::ResElf>();
    *items = nullptr;
    if (elf->m_File == nullptr) {
        return 0;
    }
    const wld::fld::data::UIShopData* first =
        static_cast<const wld::fld::data::UIShopData*>(elf->getSymbol("wld::fld::data::s_UIShopData"));
    if (first == nullptr) {
        return 0;
    }
    while (first->shop == nullptr || strcmp(first->shop, shop) != 0) {
        first++;
    }
    s32 n = 0;
    while (first[n].shop == nullptr ||
           (strcmp(first[n].shop, "END") != 0 && strcmp(first[n].shop, first->shop) == 0)) {
        n++;
    }
    *items = first;
    return n;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// ui::hud::Skip

namespace ui {
namespace hud {

Skip::Skip(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Skip");
    gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
    m_Layer.setup("Info_System_Key", m_Node, scene, false);
}

Skip::~Skip() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Does nothing. */
void Skip::close() {}

/** Builds the sign for skipping a scene once its files have loaded. Returns whether it is ready. */
bool Skip::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        float32x4_t pos = {0.0f, 0.0f, 190.0f, 0.0f};
        m_Layer.m_Model->m_Translate = pos;
    }
    m_Layer.hide();
    m_Prepared = true;
    return true;
}

/** Shows the skip key's picture and text. */
void Skip::on() {
    m_Layer.show();
    m_Layer.playAnim("Info_System_Key_On", 0, false, false, false);
    m_Layer.playAnim("Info_System_Key_TypeS", 1, false, false, false);
    msg::TextWriter* writer = m_Layer.findUI(m_Layer.m_Model, "Txt_Key")->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->resetCursor();
    msg::PrintLabel(writer, "Info_Skip");
    writer->EndPrint();
}

/** Moves the sign for skipping a scene, each frame. */
void Skip::update() {
    if (prepare()) {
        m_Layer.update();
    }
}

}  // namespace hud
}  // namespace ui

// ---------------------------------------------------------------------------------------------
// johoya: the news sellers

namespace johoya {

Data g_Data;

extern NewsEntry g_PerfectNews[] = {
    {"jperfect_code_0000", "jperfect_title_0000", "jperfect_list_0000", "STG0_00"},
    {"jperfect_code_0001", "jperfect_title_0001", "jperfect_list_0001", "STG4_15"},
    {"jperfect_code_0002", "jperfect_title_0002", "jperfect_list_0002", "STG6_54"},
    {"jperfect_code_0003", "jperfect_title_0003", "jperfect_list_0003", "STG0_00"},
    {"jperfect_code_0004", "jperfect_title_0004", "jperfect_list_0004", "STG3_20"},
    {"jperfect_code_0005", "jperfect_title_0005", "jperfect_list_0005", "STG3_30"},
    {"jperfect_code_0006", "jperfect_title_0006", "jperfect_list_0006", "STG3_32"},
    {"jperfect_code_0007", "jperfect_title_0007", "jperfect_list_0007", "STG4_05"},
    {"jperfect_code_0008", "jperfect_title_0008", "jperfect_list_0008", "STG4_15"},
    {"jperfect_code_0009", "jperfect_title_0009", "jperfect_list_0009", "STG5_43"},
    {"jperfect_code_0010", "jperfect_title_0010", "jperfect_list_0010", "STG5_43"},
    {"jperfect_code_0011", "jperfect_title_0011", "jperfect_list_0011", "STG6_54"},
    {"jperfect_code_0012", "jperfect_title_0012", "jperfect_list_0012", "STG5_43"},
    {"jperfect_code_0013", "jperfect_title_0013", "jperfect_list_0013", "STG6_54"},
    {"jperfect_code_0014", "jperfect_title_0014", "jperfect_list_0014", "STG4_15"},
    {"jperfect_code_0015", "jperfect_title_0015", "jperfect_list_0015", "STG7_20"},
    {nullptr, nullptr, nullptr, nullptr},
};

extern NewsEntry g_KetiNews[] = {
    {"jketi_code_0000", "jketi_title_0000", "jketi_list_0000", "STG0_00"},
    {"jketi_code_0002", "jketi_title_0002", "jketi_list_0002", "STG0_00"},
    {"jketi_code_0003", "jketi_title_0003", "jketi_list_0003", "STG0_00"},
    {"jketi_code_0004", "jketi_title_0004", "jketi_list_0004", "STG0_00"},
    {"jketi_code_0005", "jketi_title_0005", "jketi_list_0005", "STG1_17"},
    {"jketi_code_0006", "jketi_title_0006", "jketi_list_0006", "STG1_17"},
    {"jketi_code_0007", "jketi_title_0007", "jketi_list_0007", "STG2_25"},
    {"jketi_code_0008", "jketi_title_0008", "jketi_list_0008", "STG2_25"},
    {"jketi_code_0009", "jketi_title_0009", "jketi_list_0009", "STG2_25"},
    {"jketi_code_0010", "jketi_title_0010", "jketi_list_0010", "STG2_22"},
    {"jketi_code_0011", "jketi_title_0011", "jketi_list_0011", "STG2_25"},
    {"jketi_code_0012", "jketi_title_0012", "jketi_list_0012", "STG3_32"},
    {"jketi_code_0013", "jketi_title_0013", "jketi_list_0013", "STG3_32"},
    {"jketi_code_0014", "jketi_title_0014", "jketi_list_0014", "STG3_32"},
    {"jketi_code_0015", "jketi_title_0015", "jketi_list_0015", "STG3_32"},
    {"jketi_code_0016", "jketi_title_0016", "jketi_list_0016", "STG3_32"},
    {"jketi_code_0017", "jketi_title_0017", "jketi_list_0017", "STG4_15"},
    {"jketi_code_0018", "jketi_title_0018", "jketi_list_0018", "STG4_15"},
    {"jketi_code_0019", "jketi_title_0019", "jketi_list_0019", "STG4_15"},
    {"jketi_code_0020", "jketi_title_0020", "jketi_list_0020", "STG4_15"},
    {"jketi_code_0021", "jketi_title_0021", "jketi_list_0021", "STG4_15"},
    {"jketi_code_0022", "jketi_title_0022", "jketi_list_0022", "STG5_43"},
    {"jketi_code_0023", "jketi_title_0023", "jketi_list_0023", "STG5_43"},
    {"jketi_code_0024", "jketi_title_0024", "jketi_list_0024", "STG5_43"},
    {"jketi_code_0025", "jketi_title_0025", "jketi_list_0025", "STG5_43"},
    {"jketi_code_0026", "jketi_title_0026", "jketi_list_0026", "STG5_43"},
    {"jketi_code_0027", "jketi_title_0027", "jketi_list_0027", "STG6_54"},
    {"jketi_code_0028", "jketi_title_0028", "jketi_list_0028", "STG6_54"},
    {"jketi_code_0029", "jketi_title_0029", "jketi_list_0029", "STG6_54"},
    {"jketi_code_0030", "jketi_title_0030", "jketi_list_0030", "STG6_54"},
    {"jketi_code_0031", "jketi_title_0031", "jketi_list_0031", "STG6_54"},
    {"jketi_code_0032", "jketi_title_0032", "jketi_list_0032", "STG7_20"},
    {"jketi_code_0033", "jketi_title_0033", "jketi_list_0033", "STG7_20"},
    {"jketi_code_0034", "jketi_title_0034", "jketi_list_0034", "STG7_20"},
    {"jketi_code_0035", "jketi_title_0035", "jketi_list_0035", "STG7_20"},
    {"jketi_code_0036", "jketi_title_0036", "jketi_list_0036", "STG7_20"},
    {"jketi_code_0037", "jketi_title_0037", "jketi_list_0037", "STG8_16"},
    {"jketi_code_0038", "jketi_title_0038", "jketi_list_0038", "STG8_16"},
    {nullptr, nullptr, nullptr, nullptr},
};

namespace {

static const NewsEntry s_LuigiNews[] = {
    {"gor_luigi_talk_0000", "gor_luigi_title_0000", "", "STG1_17"},
    {"gor_luigi_talk_0001", "gor_luigi_title_0001", "", "STG2_25"},
    {"gor_luigi_talk_0002", "gor_luigi_title_0002", "", "STG3_32"},
    {"gor_luigi_talk_0003", "gor_luigi_title_0003", "", "STG4_15_05"},
    {"gor_luigi_talk_0004", "gor_luigi_title_0004", "", "STG5_43"},
    {"gor_luigi_talk_0005", "gor_luigi_title_0005", "", "STG6_54"},
    {"gor_luigi_talk_0006", "gor_luigi_title_0006", "", "STG7_20"},
    {"gor_luigi_talk_0007", "gor_luigi_title_0007", "", "STG8_END"},
    {nullptr, nullptr, nullptr, nullptr},
};

/**
 * Counts the news of the table of `meshead` the story has reached, or with `fill` enters them into g_Data's
 * entries; returns their number.
 */
// FAKE: used: the game passes the table's name, which the link would otherwise put into the function, because all
// callers pass the same.
__attribute__((used)) s32 MakeEntries(const char* meshead, bool fill) {
    s32 current = GetEventNo(as::string(pouch::g_PouchData->gswEvent).c_str());
    const NewsEntry* news;
    if (strcmp(meshead, "jperfect_code") == 0) {
        news = g_PerfectNews;
    } else if (strcmp(meshead, "jketi_code") == 0) {
        news = g_KetiNews;
    } else {
        news = s_LuigiNews;
    }
    if (news->code == nullptr) {
        return 0;
    }
    s32 count = 0;
    // FAKE: branch hint: it puts the loop that counts first and the loop that fills last, as in the game.
    if (__builtin_expect_with_probability(!fill, 1, 0.6)) {
        for (s32 i = 0; news[i].code != nullptr; i++) {
            s32 no = GetEventNo(news[i].event);
            count += no != -1 && no <= current;
        }
        return count;
    }
    for (s32 i = 0; news[i].code != nullptr; i++) {
        s32 no = GetEventNo(news[i].event);
        if (no != -1 && no <= current) {
            g_Data.m_Entries[count].m_EventNo = no;
            g_Data.m_Entries[count].m_Title = news[i].title;
            g_Data.m_Entries[count].m_Kind = 9;
            g_Data.m_Entries[count].m_Cost = 5;
            g_Data.m_Entries[count].m_No = i;
            count++;
        }
    }
    return count;
}

}  // namespace

/** Makes the list of the news a seller can tell now; `meshead` picks the table. */
void DataAlloc(as::string& meshead) {
    nn::util::Strlcpy(g_Data.m_Prefix, meshead.c_str(), PREFIX_LENGTH);
    g_Data.m_Count = MakeEntries(g_Data.m_Prefix, false);
    g_Data.m_Entries =
        static_cast<Entry*>(g_ScriptAllocator.Allocate(g_Data.m_Count * sizeof(Entry) + PREFIX_LENGTH, 0x20));
    memset(g_Data.m_Entries, 0, g_Data.m_Count * sizeof(Entry) + PREFIX_LENGTH);
    g_Data.m_Label = reinterpret_cast<char*>(g_Data.m_Entries + g_Data.m_Count);
    MakeEntries(g_Data.m_Prefix, true);
}

/** Flag `no` of `flags`, 0 or 1. */
s32 GetFlag(const Flags* flags, s16 no) {
    // The bit's mask and position, then one test after the switch.
    // FAKE: the result passes through 16 bits, so that each case sets the shift and the mask as constants, as
    // in the game.
    u32 shift;
    u32 mask;
    switch (no & 7) {
    case 0:
        mask = 0x01;
        shift = 0;
        break;
    case 1:
        mask = 0x02;
        shift = 1;
        break;
    case 2:
        mask = 0x04;
        shift = 2;
        break;
    case 3:
        mask = 0x08;
        shift = 3;
        break;
    case 4:
        mask = 0x10;
        shift = 4;
        break;
    case 5:
        mask = 0x20;
        shift = 5;
        break;
    case 6:
        mask = 0x40;
        shift = 6;
        break;
    case 7:
        mask = 0x80;
        shift = 7;
        break;
    }
    return static_cast<u16>((mask & reinterpret_cast<const u8*>(flags)[no / 8]) >> shift);
}

/** The `labelIndex`th of Ishnail's news not read yet: its label, title and price. */
bool MakeKetiNewjohoLabel(s32 labelIndex, as::string& retLabel, as::string& retTitle, s32& retCostCoin) {
    s32 n = 0;
    for (s32 i = 0; i < g_Data.m_Count; i++) {
        if (GetFlag(g_Data.m_ReadFlags + FLAGS_KETI, g_Data.m_Entries[i].m_No) == 0) {
            if (n == labelIndex) {
                retTitle = g_KetiNews[g_Data.m_Entries[i].m_No].title;
                retLabel = g_KetiNews[g_Data.m_Entries[i].m_No].code;
                retCostCoin = g_Data.m_Entries[i].m_Cost;
                g_Data.m_Index = i;
                return true;
            }
            n++;
        }
    }
    *g_Data.m_Label = '\0';
    retLabel = g_Data.m_Label;
    retTitle = g_Data.m_Label;
    retCostCoin = 0;
    return false;
}

/** The label ("<prefix>_<no>") of the `labelIndex`th news read before and not told again on this visit. */
as::string GetKetiOldjohoLabel(s32 labelIndex) {
    s32 n = 0;
    for (s32 i = 0; i < g_Data.m_Count; i++) {
        if (GetFlag(g_Data.m_ReadFlags + FLAGS_KETI, g_Data.m_Entries[i].m_No) != 0 && (g_Data.m_Entries[i].m_Flags & ENTRY_READ) == 0) {
            const Entry& entry = g_Data.m_Entries[i];
            if (n == labelIndex) {
                sprintf(g_Data.m_Label, "%s_%04d", g_Data.m_Prefix, entry.m_No);
                g_Data.m_Index = i;
                return as::string(g_Data.m_Label);
            }
            n++;
        }
    }
    *g_Data.m_Label = '\0';
    return as::string(g_Data.m_Label);
}

}  // namespace johoya

// ---------------------------------------------------------------------------------------------
// badgeshop: the badge shops' stock

namespace badgeshop {

pouch::BadgeShopWork* g_Data;

namespace {

/** The item table index of `item`: 0 for a key of another kind. */
inline s32 ItemIndex(const ItemKey& item) {
    switch (item.type) {
    case ITEM_KEY_INDEX:
        return static_cast<s32>(reinterpret_cast<intptr_t>(item.id));
    case ITEM_KEY_STRING:
        // FAKE: the copy of GetItemIndex with a 32-bit result.
        return wld::fld::data::GetItemIndexNarrow(item.id);
    default:
        return 0;
    }
}

/** The name of `item`, for a key that holds one. */
inline const char* ItemName(const ItemKey& item) {
    if (item.type == ITEM_KEY_INDEX || item.type == ITEM_KEY_STRING) {
        return item.id;
    }
    if (item.type == ITEM_KEY_POINTER) {
        // FAKE: the pointer kind's id is read as a number, which keeps a case of its own for it and the order
        // of the key types in BottakuruDec's test.
        return reinterpret_cast<const char*>(*reinterpret_cast<const uintptr_t*>(&item.id));
    }
    return nullptr;
}

/** Adds `add` (clamped to [0, KIND_MAX]) to badge `index` in `bits`; the new count. */
inline s16 AddKind(u8* bits, s32 index, s32 add) {
    s32 slot = index & 3;
    u16 mask;
    s32 shift;
    switch (slot) {
    case 0:
        mask = 0x3;
        shift = 0;
        break;
    case 1:
        mask = 0xc;
        shift = 2;
        break;
    case 2:
        mask = 0x30;
        shift = 4;
        break;
    case 3:
        mask = 0xc0;
        shift = 6;
        break;
    default:
        __builtin_unreachable();
    }
    u8& byte = bits[(s16)index / 4];
    s16 kind = ((byte & mask) >> shift) + add;
    kind = std::min<s16>(kind, KIND_MAX);
    if (kind < 0) {
        kind = 0;
    }
    byte &= ~mask;
    byte += static_cast<u16>(kind) << shift;
    return kind;
}

/** One more of badge `index` in `bits` (at most KIND_MAX), and one less (at least 0). */
inline void IncKind(u8* bits, s32 index) {
    AddKind(bits, index, 1);
}
/** One badge less of the kind `index`. */
inline void DecKind(u8* bits, s32 index) {
    AddKind(bits, index, -1);
}

/** Adds one of each item of the shop `shop` to `bits`. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
template <u8 (pouch::BadgeShopWork::*Kinds)[0x80]>
__attribute__((always_inline)) inline void StockShop(const char* shop) {
    s32 count;
    const wld::fld::data::UIShopData* items = FindShop(shop, &count);
    for (s32 i = 0; i < count; i++) {
        IncKind(g_Data->*Kinds, GetItemIndex(items[i].item));
    }
}

/**
 * The story event `name` has been reached. GswEvent::CompareNo is called with the name in the place of the
 * object, which it does not read (as in src/fs/manager.cpp).
 */
inline bool IsEventReached(const char* name) {
    as::string v(name);
    const char* s = v.c_str();
    return static_cast<u32>(reinterpret_cast<const pouch::GswEvent*>(s)->CompareNo(s)) < 2;
}

// The save variable of Charlieton's shelf slot `slot` (0 to 3): the index of its goods in his shop, or
// BOTTAKURU_SOLD.
const char* const BOTTAKURU_SLOT = "GSW_GOR_BOTAKURU0_%d";
const s32 BOTTAKURU_SLOTS = 4;
const s32 BOTTAKURU_SOLD = 0x1f;

/** The index of the item called `name` in the item table, or -1 as a u32. */
// FAKE: wld::fld::data::GetItemIndex written in this file with a size_t result, so that "none" and the index
// meet as 64-bit values before UpdateBottakuruTable compares them.
inline size_t FindItemIndex(const char* name) {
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

/** A badge of Charlieton's stock with the random rank UpdateBottakuruTable sorts by. */
struct BottakuruPick {
    s32 item;
    s32 rank;
};
const s32 BOTTAKURU_PICKS = 32;

}  // namespace

/** Clears the badge shops' stock and fills it from the shop tables. */
void Init() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    g_Data = &pouch->badgeShopWork;
    pouch->badgeShopWork.badgeBteresaHead = 0;
    pouch->badgeShopWork.badgeBteresaNext = 0;
    memset(&pouch->badgeShopWork, 0, offsetof(pouch::BadgeShopWork, badgeTableFlag));
    pouch->badgeShopWork.badgeTableFlag = 1;
    StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table");
    StockShop<&pouch::BadgeShopWork::badgeTableStarmaniac>("badge_starmaniac_table");
    StockShop<&pouch::BadgeShopWork::badgeItemTableBottakuru>("badge_bottakuru_table");
    UpdateSpecialTable();
    UpdateBottakuruTable();
    StockShop<&pouch::BadgeShopWork::badgeItemTableBteresa>("badge_bteresa_table");
}

/** Adds `add` to the count of `item` in `bits`, kept between 0 and KIND_MAX; the new count. */
s16 AddCount(u8* bits, const ItemKey& item, s32 add) {
    return AddKind(bits, ItemIndex(item), add);
}

const s32 BADGE_TABLE_BYTES = 0x80;

/**
 * One less of badge `index` in `bits`, for an index from the script: its default value stands for the first
 * badge, and 0 for none.
 */
static inline void DecScriptKind(u8* bits, s32 index) {
    u16 mask;
    s32 at;
    s32 shift;
    if (index == -250000000) {
        at = 0;
        shift = 0;
        mask = 0x3;
    } else {
        if (index == 0) {
            return;
        }
        at = index;
        switch (index & 3) {
        case 0:
            shift = 0;
            mask = 0x3;
            break;
        case 1:
            shift = 2;
            mask = 0xc;
            break;
        case 2:
            shift = 4;
            mask = 0x30;
            break;
        case 3:
            shift = 6;
            mask = 0xc0;
            break;
        default:
            __builtin_unreachable();
        }
    }
    u8& byte = bits[(s16)at / 4];
    s16 kind = ((byte & mask) >> shift) - 1;
    kind = std::min<s16>(kind, KIND_MAX);
    if (kind < 0) {
        kind = 0;
    }
    byte &= ~mask;
    byte += static_cast<u16>(kind) << shift;
}

/** Save flag `name` is set. */
static inline bool IsFlagSet(const char* name) {
    return pouch::g_Switch->getGswf(name);
}

/** Puts badge `id` on offer when the shop has it and the player has not picked it up yet. */
// FAKE: always_inline: the game has every call inlined.
__attribute__((always_inline)) static inline void OfferUnlessCollected(const char* id) {
    s32 index = GetItemIndex(id);
    if (IsFlagSet(wld::fld::item::GetCollectedFlag(id).c_str())) {
        return;
    }
    const u8* bits = g_Data->badgeTableSpecial;
    // The script's default value reads the first badge's kind.
    s32 at;
    s32 shift;
    u16 mask;
    if (index == -250000000) {
        at = 0;
        shift = 0;
        mask = 0x3;
    } else {
        at = index;
        switch (static_cast<s64>(index) & 3) {
        case 0:
            shift = 0;
            mask = 0x3;
            break;
        case 1:
            shift = 2;
            mask = 0xc;
            break;
        case 2:
            shift = 4;
            mask = 0x30;
            break;
        case 3:
            shift = 6;
            mask = 0xc0;
            break;
        default:
            __builtin_unreachable();
        }
    }
    if (((bits[(s16)at / 4] & mask) >> shift) != 0) {
        g_Data->badgeTableBargain[g_Data->badgeSpecialSu].itemNo = index;
        g_Data->badgeSpecialSu++;
    }
}

/** The two bits of badge `index` in `bits`. */
static inline s32 KindAt(const u8* bits, s64 index) {
    s32 slot = index & 3;
    s32 shift = slot * 2;
    u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
    return (bits[(s16)index / 4] & mask) >> shift;
}

/** Badge `index` is already on offer. */
static inline bool IsOffered(s64 index) {
    s32 count = g_Data->badgeSpecialSu;
    const pouch::BadgeBargain* item = g_Data->badgeTableBargain;
    if (count > 0) {
        for (u64 n = count; n != 0; n--, item++) {
            if (static_cast<u32>(item->itemNo) == index) {
                return true;
            }
        }
    }
    return false;
}

/** Adds the special badges of each stage that was cleared, once each. */
void UpdateSpecialTable() {
    // The special badges of each stage, once the story is past the stage's end.
    if (IsEventReached("STG1_16") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_1_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_1_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_1_clear");
    }
    if (IsEventReached("STG2_25") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_2_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_2_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_2_clear");
    }
    if (IsEventReached("STG3_32") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_3_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_3_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_3_clear");
    }
    if (IsEventReached("STG4_15_02") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_4_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_4_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_4_clear");
    }
    if (IsEventReached("STG5_33") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_5_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_5_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_5_clear");
    }
    if (IsEventReached("STG6_53") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_6_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_6_CLEAR", true);
        StockShop<&pouch::BadgeShopWork::badgeTableSpecial>("badge_special_table_stage_6_clear");
    }
    if (IsEventReached("STG7_20") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_7_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_7_CLEAR", true);
    }
    if (IsEventReached("STG8_16") && !pouch::g_Switch->getGswf("GSWF_EVT_BADGE_STAGE_8_CLEAR")) {
        pouch::g_Switch->setGswf("GSWF_EVT_BADGE_STAGE_8_CLEAR", true);
    }
    // The shop's sale starts again: nothing sold, and up to five of the special badges, drawn at
    // random from the stock, on offer.
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        std::string flag = std::move(std::to_string(i).insert(0, "GSWF_EVT_BADGESHOP_SOLDOUT_"));
        pouch::g_Switch->setGswf(flag.c_str(), false);
    }
    u8 picked[0x80];
    g_Data->badgeSpecialSu = 0;
    g_Data->badgeThrowSu = 0;
    std::memset(picked, 0, sizeof(picked));
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        g_Data->badgeTableBargain[i].itemNo = 0;
    }
    OfferUnlessCollected("ITEM_BADGE_MUSIC_CHANGE");
    OfferUnlessCollected("ITEM_BADGE_YATTUKE_ATTACK");
    // The special badges not on offer yet: one to the pick, in `picked`.
    s16 total = 0;
    s16 left = 0;
    s16 rare = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (KindAt(g_Data->badgeTableSpecial, i) != 0 && !IsOffered(i)) {
            SetKind(picked, i, 1);
            left++;
            total++;
        }
    }
    s16 want = total < 5 ? total : 5;
    // Past the third pick only badges that are not rare.
    while (g_Data->badgeSpecialSu + g_Data->badgeThrowSu < want) {
        if (g_Data->badgeSpecialSu < 3 || rare == 0) {
            s32 pick = 0;
            if (left != 0) {
                std::uniform_int_distribution<s32> dist(0, static_cast<u16>(left < 0 ? -left : left) - 1);
                pick = dist(math::g_RandomEngine);
            }
            s32 n = 0;
            for (s64 i = 0; i != 0x200; i++) {
                if ((KindAt(picked, i) & 1) != 0) {
                    if (n == pick) {
                        s32 kind = KindAt(picked, i);
                        g_Data->badgeTableBargain[g_Data->badgeSpecialSu].itemNo = i;
                        g_Data->badgeSpecialSu++;
                        SetKind(picked, i, 0);
                        left -= kind & 1;
                        if ((kind & 2) != 0) {
                            rare--;
                        }
                        break;
                    }
                    n++;
                }
            }
        }
    }
    // FAKE: the first byte is copied before the loop, as in the game.
    g_Data->badgeTableThrow[0] = g_Data->badgeTableSpecial[0];
    for (s32 i = 1; i < BADGE_TABLE_BYTES; i++) {
        g_Data->badgeTableThrow[i] = g_Data->badgeTableSpecial[i];
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        DecScriptKind(g_Data->badgeTableThrow, g_Data->badgeTableBargain[i].itemNo);
    }
    for (s64 i = 0; i != 0x200; i++) {
        if (KindAt(g_Data->badgeTableSpecial, i) != 0) {
            ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data");
        }
    }
    for (s64 i = 0; i < g_Data->badgeSpecialSu; i++) {
        ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data");
    }
}

/** The order of two picks by rank. */
static s32 CompareRank(const void* a, const void* b) {
    const BottakuruPick* left = static_cast<const BottakuruPick*>(a);
    const BottakuruPick* right = static_cast<const BottakuruPick*>(b);
    if (left->rank < right->rank) {
        return -1;
    }
    return left->rank > right->rank;
}

/** Puts four of Charlieton's badges, drawn at random from his stock, on his shelf. */
void UpdateBottakuruTable() {
    BottakuruPick picks[BOTTAKURU_PICKS];
    for (s32 i = 0; i < BOTTAKURU_PICKS; i++) {
        picks[i].rank = 200;
        picks[i].item = 0;
    }
    // GetKind written out.
    s64 badge = 0;
    s32 count = 0;
    for (; badge != 0x200; badge++) {
        const u8* bits = g_Data->badgeItemTableBottakuru;
        s32 slot = badge & 3;
        s32 shift = slot * 2;
        u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
        s32 kind = (bits[(s16)badge / 4] & mask) >> shift;
        for (s32 n = 0; n < kind; n++) {
            picks[count].rank = math::Randi(99);
            picks[count].item = badge;
            if (count++ >= BOTTAKURU_PICKS - 2) {
                goto sort;
            }
        }
    }
sort:
    qqsort(picks, BOTTAKURU_PICKS, sizeof(BottakuruPick), CompareRank);
    const wld::fld::data::UIShopData* items;
    s32 itemCount = FindShopCount("badge_bottakuru_table", &items);
    for (s32 slot = 0; slot < BOTTAKURU_SLOTS; slot++) {
        char name[0x40];
        sprintf(name, BOTTAKURU_SLOT, slot);
        pouch::g_Switch->setGsw(name, BOTTAKURU_SOLD);
    }
    for (s32 slot = 0; slot < BOTTAKURU_SLOTS; slot++) {
        for (s32 i = 0; i != itemCount && i < BOTTAKURU_PICKS; i++) {
            if (picks[slot].item == static_cast<s32>(FindItemIndex(items[i].item))) {
                char name[0x40];
                sprintf(name, BOTTAKURU_SLOT, slot);
                pouch::g_Switch->setGsw(name, i);
            }
        }
    }
}

/**
 * If Mario has the casino card `item` and its flag `flag` is not set yet: sets it and adds the goods of the
 * shop `shop` to the bunny Boo's.
 */
// FAKE: always_inline: the game has the four copies inlined, each laid out alike.
__attribute__((always_inline)) inline void StockCard(const char* item, const char* flag, const char* shop) {
    if (pouch::g_PouchData->checkItem(item) != 0 && !pouch::g_Switch->getGswf(flag)) {
        pouch::g_Switch->setGswf(flag, true);
        StockShop<&pouch::BadgeShopWork::badgeItemTableBteresa>(shop);
    }
}

/** Adds the badges that each casino card opens to the bunny Boo's stock. */
void TeresaBadgeItemListInit() {
    StockCard("ITEM_KEY_MINIGAME1CARD", "GSWF_EVT_YUUGI_CARD_SPECIAL", "badge_bteresa_table_card_special");
    StockCard("ITEM_KEY_MINIGAME4CARD", "GSWF_EVT_YUUGI_CARD_SILVER", "badge_bteresa_table_card_silver");
    StockCard("ITEM_KEY_MINIGAME3CARD", "GSWF_EVT_YUUGI_CARD_GOLD", "badge_bteresa_table_card_gold");
    StockCard("ITEM_KEY_MINIGAME2CARD", "GSWF_EVT_YUUGI_CARD_PLATINUM", "badge_bteresa_table_card_platinum");
}

/** One more of `item` among the thrown and the special badges. */
void ThrowInc(const ItemKey& item) {
    IncKind(g_Data->badgeTableThrow, ItemIndex(item));
    IncKind(g_Data->badgeTableSpecial, ItemIndex(item));
}

/** Counts the badge `id` as thrown away. */
// FAKE: a function of its own, so that ~Item still ends with a jump to Chr::~Chr, as in the game.
void ThrowIncByName(const char* id) {
    const ItemKey key = {ITEM_KEY_STRING, id};
    ThrowInc(key);
}

/** Takes a badge off the list of those thrown away and off the stock of the special shop. */
void ThrowDec(const ItemKey& item) {
    DecKind(g_Data->badgeTableThrow, ItemIndex(item));
    DecKind(g_Data->badgeTableSpecial, ItemIndex(item));
}

/** Adds a badge to the stock of the special shop. */
void SpecialInc(const ItemKey& item) {
    IncKind(g_Data->badgeTableSpecial, ItemIndex(item));
}

/** Takes a badge off the stock of the special shop. */
void SpecialDec(const ItemKey& item) {
    DecKind(g_Data->badgeTableSpecial, ItemIndex(item));
}

/** Adds a badge to the stock of Dazzle. */
void StarmaniacInc(const ItemKey& item) {
    IncKind(g_Data->badgeTableStarmaniac, ItemIndex(item));
}

/** Takes a badge off the stock of Dazzle. */
void StarmaniacDec(const ItemKey& item) {
    DecKind(g_Data->badgeTableStarmaniac, ItemIndex(item));
}

/** Adds a badge to the stock of Charlieton. */
void BottakuruInc(const ItemKey& item) {
    IncKind(g_Data->badgeItemTableBottakuru, ItemIndex(item));
}

/** One less in Charlieton's stock; a slot of his shelf that showed the badge is sold. */
void BottakuruDec(const ItemKey& item) {
    DecKind(g_Data->badgeItemTableBottakuru, ItemIndex(item));
    const wld::fld::data::UIShopData* items;
    s32 itemCount = FindShopCount("badge_bottakuru_table", &items);
    char name[0x40];
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll(full)
    for (s32 slot = 0; slot < BOTTAKURU_SLOTS; slot++) {
        sprintf(name, BOTTAKURU_SLOT, slot);
        s32 shelf = pouch::g_Switch->getGsw(name);
        if (shelf < itemCount && items[shelf].item != nullptr && strcmp(items[shelf].item, ItemName(item)) == 0) {
            pouch::g_Switch->setGsw(name, BOTTAKURU_SOLD);
            return;
        }
    }
}

/** Adds a badge to the stock of the bunny Boo. */
void BunnyTeresaInc(const ItemKey& item) {
    IncKind(g_Data->badgeItemTableBteresa, ItemIndex(item));
}

/** Takes a badge off the stock of the bunny Boo. */
void BunnyTeresaDec(const ItemKey& item) {
    DecKind(g_Data->badgeItemTableBteresa, ItemIndex(item));
}

/** How many of Charlieton's four shelf slots hold goods. */
s32 GetBottakuruKinds() {
    s32 itemCount = wld::fld::data::GetShopItemCount("badge_bottakuru_table");
    char name[0x40];
    s32 kinds = 0;
    for (s32 slot = 0; slot < BOTTAKURU_SLOTS; slot++) {
        sprintf(name, BOTTAKURU_SLOT, slot);
        if (pouch::g_Switch->getGsw(name) < itemCount) {
            kinds++;
        }
    }
    return kinds;
}

/** How many of the badge `item` the special stock holds, 0 to 3. */
// FAKE: noinline: the game calls it. GetKind is written out: the game reads the table before the index.
__attribute__((noinline)) s32 GetSpecialZaikoCount(const ItemKey& item) {
    const u8* bits = g_Data->badgeTableSpecial;
    s64 index = ItemIndex(item);
    s32 shift;
    u16 mask;
    switch (index & 3) {
    case 0:
        shift = 0;
        mask = 0x3;
        break;
    case 1:
        shift = 2;
        mask = 0xc;
        break;
    case 2:
        shift = 4;
        mask = 0x30;
        break;
    case 3:
        shift = 6;
        mask = 0xc0;
        break;
    default:
        __builtin_unreachable();
    }
    return (bits[(s16)index / 4] & mask) >> shift;
}

}  // namespace badgeshop

// ---------------------------------------------------------------------------------------------
// muj_10: the crowd of sailors and Embers on the ship

namespace muj_10 {
/**
 * The update of the Embers that set_elmosalpha_func installs, and of the sailors that step back
 * (suifu_stepping_back).
 */
void updateElmosAlpha(wld::fld::nannpc::NanNpc* npc);
void updateSteppingBack(wld::fld::nannpc::NanNpc* npc);
}  // namespace muj_10

// The sailors are the crowd's NPCs 0 to 93, the Embers 94 to 153.
static const s32 SUIFU_NUM = 94;
static const s32 ELMOS_END = 154;
// The sailors suifu_stepping_back moves back.
static const s32 STEPPING_BACK_START = 50;

// NanNpc::mode of a sailor stepping back: moving, and arrived.
static const s32 STEP_MOVE = 100;
static const s32 STEP_DONE = 110;

/** A position the natives place things from (the map's base point). */
static math::Vec3 s_BasePos(45.0f, -2.5f, 0.0f);

/** The crowd: the sailors' motions (wait, run), then the Embers'. */
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"ボロ水夫", "N_WaitA1", 0.0f},
    {"ボロ水夫", "N_WaitA1", 2.0f},
    {"ボロ水夫", "N_WaitA1", 4.0f},
    {"ボロ水夫", "N_WaitA1", 6.0f},
    {"ボロ水夫", "N_WaitA1", 8.0f},
    {"ボロ水夫", "N_WaitA1", 10.0f},
    {"ボロ水夫", "N_WaitA1", 12.0f},
    {"ボロ水夫", "N_WaitA1", 14.0f},
    {"ボロ水夫", "N_WaitA1", 16.0f},
    {"ボロ水夫", "N_WaitA1", 18.0f},
    {"ボロ水夫", "N_WaitA1", 20.0f},
    {"ボロ水夫", "N_WaitA1", 22.0f},
    {"ボロ水夫", "N_WaitA1", 24.0f},
    {"ボロ水夫", "N_WaitA1", 26.0f},
    {"ボロ水夫", "N_WaitA1", 28.0f},
    {"ボロ水夫", "N_WaitA1", 30.0f},
    {"ボロ水夫", "N_WaitA1", 32.0f},
    {"ボロ水夫", "N_WaitA1", 34.0f},
    {"ボロ水夫", "N_WaitA1", 36.0f},
    {"ボロ水夫", "N_WaitA1", 38.0f},
    {"エルモス", "N_WaitB1", 0.0f},
    {"エルモス", "N_WaitB1", 2.0f},
    {"エルモス", "N_WaitB1", 4.0f},
    {"エルモス", "N_WaitB1", 6.0f},
    {"エルモス", "N_WaitB1", 8.0f},
    {"エルモス", "N_WaitB1", 10.0f},
    {"エルモス", "N_WaitB1", 12.0f},
    {"エルモス", "N_WaitB1", 14.0f},
    {"エルモス", "N_WaitB1", 16.0f},
    {"エルモス", "N_WaitB1", 18.0f},
    {"ボロ水夫", "N_RunA1", 0.0f},
    {"ボロ水夫", "N_RunA1", 2.0f},
    {"ボロ水夫", "N_RunA1", 4.0f},
    {"ボロ水夫", "N_RunA1", 6.0f},
    {"ボロ水夫", "N_RunA1", 8.0f},
    {"ボロ水夫", "N_RunA1", 10.0f},
    {"ボロ水夫", "N_RunA1", 12.0f},
    {"ボロ水夫", "N_RunA1", 14.0f},
    {"ボロ水夫", "N_RunA1", 16.0f},
    {"ボロ水夫", "N_RunA1", 18.0f},
    {nullptr, nullptr, 0.0f},
};

/**
 * The motion sequences (entries of s_Entries in pairs, ended by -1): the sailors' run and wait, and the
 * Embers' wait.
 */
static const s16 s_SuifuRunAnime[] = {30, 30, 31, 31, 32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39, -1};
static const s16 s_SuifuWaitAnime[] = {
    0,
    0,
    1,
    1,
    2,
    2,
    3,
    3,
    4,
    4,
    5,
    5,
    6,
    6,
    7,
    7,
    8,
    8,
    9,
    9,
    10,
    10,
    11,
    11,
    12,
    12,
    13,
    13,
    14,
    14,
    15,
    15,
    16,
    16,
    17,
    17,
    18,
    18,
    19,
    19,
    -1,
};
static const s16 s_ElmosAnime[] = {20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, -1};

namespace {

/** Where each sailor and Ember stands, in tenths from s_BasePos, and the sailors' directions. */
struct SuifuPlace {
    s16 x, y, z;
    s16 dir;
};

}  // namespace

struct ElmosPlace {
    s16 x, y, z;
};
static const SuifuPlace s_SuifuPlaces[SUIFU_NUM] = {
    {8, 120, -206, 269},
    {-17, 120, -283, 270},
    {21, 120, -308, 270},
    {33, 120, -308, 270},
    {-17, 120, -295, 270},
    {-6, 120, -220, 270},
    {-4, 120, -205, 270},
    {0, 120, -193, 270},
    {23, 120, -250, 270},
    {7, 120, -191, 270},
    {43, 120, -215, 270},
    {54, 120, -201, 270},
    {23, 120, -177, 270},
    {11, 120, -169, 270},
    {6, 120, -154, 270},
    {22, 120, -159, 270},
    {-7, 120, -262, 270},
    {40, 120, -203, 270},
    {-4, 120, -185, 270},
    {0, 120, -275, 270},
    {26, 120, -264, 270},
    {40, 120, -223, 270},
    {34, 120, -169, 270},
    {33, 120, -186, 270},
    {30, 120, -216, 270},
    {9, 120, -233, 270},
    {14, 120, -219, 270},
    {25, 120, -200, 270},
    {50, 120, -211, 270},
    {33, 120, -259, 270},
    {10, 120, -295, 270},
    {10, 120, -284, 270},
    {-1, 120, -307, 270},
    {4, 120, -299, 270},
    {13, 120, -253, 270},
    {20, 120, -292, 270},
    {13, 120, -253, 270},
    {34, 120, -236, 269},
    {35, 120, -247, 270},
    {31, 120, -241, 270},
    {49, 120, -193, 270},
    {3, 120, -258, 270},
    {11, 120, -240, 270},
    {1, 120, -264, 270},
    {39, 120, -232, 270},
    {15, 120, -266, 270},
    {25, 120, -286, 270},
    {40, 120, -252, 270},
    {14, 120, -272, 270},
    {22, 120, -280, 271},
    {-325, 79, -124, 90},
    {-306, 79, -116, 90},
    {-310, 79, -139, 90},
    {-293, 79, -124, 90},
    {-279, 79, -112, 90},
    {-253, 79, -113, 90},
    {-224, 79, -122, 90},
    {-267, 79, -128, 90},
    {-251, 79, -130, 90},
    {-257, 79, -203, 90},
    {-269, 79, -192, 90},
    {-281, 79, -184, 90},
    {-292, 79, -174, 90},
    {-307, 79, -154, 90},
    {-294, 79, -151, 90},
    {-290, 79, -163, 90},
    {-294, 79, -135, 90},
    {-278, 79, -131, 90},
    {-271, 79, -176, 90},
    {-255, 79, -102, 90},
    {-258, 79, -139, 90},
    {-270, 79, -153, 90},
    {-267, 79, -144, 90},
    {-274, 79, -145, 90},
    {-274, 79, -163, 90},
    {-257, 79, -163, 90},
    {-225, 69, -105, 90},
    {-207, 69, -115, 90},
    {-227, 69, -141, 90},
    {-237, 69, -180, 90},
    {-219, 69, -168, 90},
    {-229, 69, -195, 90},
    {-234, 69, -215, 90},
    {-247, 69, -220, 90},
    {-250, 69, -192, 90},
    {-233, 69, -142, 90},
    {-231, 69, -158, 90},
    {-215, 69, -152, 90},
    {-206, 69, -137, 90},
    {-238, 69, -167, 90},
    {-227, 69, -174, 90},
    {-244, 69, -201, 90},
    {-205, 69, -125, 90},
    {-238, 69, -152, 90},
};
static const ElmosPlace s_ElmosPlaces[ELMOS_END - SUIFU_NUM] = {
    {-128, 167, -132},
    {-121, 191, -133},
    {-117, 157, -93},
    {-112, 145, -78},
    {-114, 167, -79},
    {-158, 145, -160},
    {-153, 144, -192},
    {-182, 145, -230},
    {-190, 145, -254},
    {-201, 145, -290},
    {-161, 175, -187},
    {-191, 179, -291},
    {-176, 175, -241},
    {-183, 218, -263},
    {-212, 219, -275},
    {-157, 219, -238},
    {-150, 218, -193},
    {-146, 217, -139},
    {-149, 219, -87},
    {-145, 218, -109},
    {-114, 283, -63},
    {-121, 283, -103},
    {-151, 240, -172},
    {-130, 283, -132},
    {-158, 283, -221},
    {-178, 283, -209},
    {-171, 283, -261},
    {-181, 283, -288},
    {-178, 249, -282},
    {-166, 198, -254},
    {-171, 252, -263},
    {-180, 253, -220},
    {-183, 196, -220},
    {-152, 196, -213},
    {-162, 196, -194},
    {-156, 213, -167},
    {-152, 213, -138},
    {-146, 233, -165},
    {-136, 233, -112},
    {-111, 208, -100},
    {-106, 209, -126},
    {-164, 184, -179},
    {-159, 183, -237},
    {-178, 184, -286},
    {-193, 264, -291},
    {-168, 245, -247},
    {-147, 238, -206},
    {-140, 243, -154},
    {-129, 243, -87},
    {-88, 244, -75},
    {-78, 209, -94},
    {-87, 251, -137},
    {-87, 276, -186},
    {-118, 276, -216},
    {-124, 253, -261},
    {-124, 253, -271},
    {-132, 252, -275},
    {-147, 252, -280},
    {-149, 250, -305},
    {-126, 257, -242},
};

/** The crowd NPC `index` as the crowd's functions name it. */
static inline wld::fld::nannpc::Id MakeId(s32 index) {
    wld::fld::nannpc::Id id;
    id.kind = wld::fld::nannpc::ID_INDEX;
    id.index = index;
    return id;
}

/** A random step of the motion sequence `table`. */
static void SetRandomAnime(wld::fld::nannpc::NanNpc* npc, const s16* table) {
    s32 count = -1;
    const s16* step = table;
    // FAKE: no code; keeps the loop that counts up to the -1, whose result is known beforehand.
    FAKE_VALUE(step);
    do {
        count++;
    } while (*step++ != -1);
    if (count != 0) {
        npc->animeNum = 1;
        table += static_cast<s32>(count * math::Randf(1.0f));
    } else {
        table = nullptr;
        npc->animeNum = 0;
    }
    // FAKE: no code; keeps one store of the table for both branches.
    FAKE_VALUE(table);
    npc->animeTable = table;
}

/** Fades an Ember in after a random wait of up to a second, over half a second. */
void muj_10::updateElmosAlpha(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    case 0:
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->subMode = math::Randi(999);
        npc->mode = 1;
        // Fall through.
    case 1:
        if (TicksToMsec(pouch::g_PouchData->fieldTime - npc->startTime) >= npc->subMode) {
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = 2;
            npc->subMode = 500;
        }
        break;
    case 2: {
        s32 elapsed = TicksToMsec(pouch::g_PouchData->fieldTime - npc->startTime);
        if (elapsed < npc->subMode) {
            s32 alpha = IntplValue(0.0f, 255.0f, 0, elapsed, npc->subMode, false);
            npc->paper->alpha = static_cast<u32>(alpha) / 255.0f;
        } else {
            npc->paper->alpha = 1.0f;
            npc->mode = 3;
        }
        break;
    }
    default:
        break;
    }
}

/** Lets a sailor step back a little, to the left. */
void muj_10::updateSteppingBack(wld::fld::nannpc::NanNpc* npc) {
    if (npc->mode != STEP_MOVE) {
        if (npc->mode != 0) {
            return;
        }
        // Starts running 0.8 back along x at 3 to 4.9 units a second.
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->mode = STEP_MOVE;
        npc->prevPos = npc->pos;
        npc->hpos = npc->pos;
        npc->hpos.set_x(npc->pos.get_x() - 0.8f);
        npc->speed = (math::Randi(19) + 30.0f) * 0.1f;
        SetRandomAnime(npc, s_SuifuRunAnime);
    }
    math::Vec3 delta;
    delta = npc->hpos - npc->prevPos;
    f32 distance = math::Vec3Static::Distance(math::Vec3::Zero(), delta);
    if (std::isnan(distance)) {
        distance = 0.0f;
    }
    f32 msec = distance * 1000.0f / npc->speed;
    f32 elapsed = static_cast<f32>(static_cast<u32>(TicksToMsec(pouch::g_PouchData->fieldTime - npc->startTime)));
    if (!(msec > elapsed)) {
        npc->pos = npc->hpos;
        npc->mode = STEP_DONE;
        // FAKE: no code; keeps the address of s_SuifuWaitAnime from being worked out before the store of the
        // step.
        FAKE_CLOBBER();
        SetRandomAnime(npc, s_SuifuWaitAnime);
    } else {
        f32 t = elapsed / msec;
        delta = delta * t;
        npc->pos = delta + npc->prevPos;
        npc->pos.set_y(npc->prevPos.get_y() + npc->optionY);
    }
}

/** Keeps the sailors' positions as the base of suifu_option_func. */
static void suifu_option_init_func() {
    for (s32 i = 0; i < SUIFU_NUM; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->prevPos = npc->pos;
    }
}

/** Raises the sailors by `ypos` from their kept positions. */
static void suifu_option_func(f32 ypos) {
    for (s32 i = 0; i < SUIFU_NUM; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->optionY = ypos;
        npc->pos.set_y(npc->prevPos.get_y() + ypos);
    }
}

/**
 * Sets the crowd up: the sailors at their places in their wait motion, the Embers at theirs, invisible until
 * set_elmosalpha_func fades them in.
 */
static void nannpc_senin_event_init() {
    wld::fld::nannpc::Setup(s_Entries, nullptr, nullptr, nullptr, ELMOS_END);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    wld::fld::nannpc::Id id0;
    wld::fld::nannpc::Id id1;
    const SuifuPlace* suifuPlace = s_SuifuPlaces;
    for (s32 i = 0; i < SUIFU_NUM; i++, suifuPlace++) {
        id0.kind = wld::fld::nannpc::ID_INDEX;
        id0.index = i;
        wld::fld::nannpc::AddNpc(id0);
        id1.kind = wld::fld::nannpc::ID_INDEX;
        id1.index = i;
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(id1, s_SuifuWaitAnime, -1.0f);
        math::Vec3 pos = math::Vec3(suifuPlace->x, suifuPlace->y, suifuPlace->z) * 0.1f + s_BasePos;
        f32 dir = suifuPlace->dir;
        wld::fld::nannpc::g_Work.table[i].pos = pos;
        wld::fld::nannpc::g_Work.table[i].dir = dir;
        wld::fld::nannpc::g_Work.table[i].paper->flags |= 4;
    }
    wld::fld::nannpc::Id id2;
    wld::fld::nannpc::Id id3;
    const ElmosPlace* elmosPlace = s_ElmosPlaces;
    for (s32 i = SUIFU_NUM; i < ELMOS_END; i++, elmosPlace++) {
        id2.kind = wld::fld::nannpc::ID_INDEX;
        id2.index = i;
        wld::fld::nannpc::AddNpc(id2);
        id3.kind = wld::fld::nannpc::ID_INDEX;
        id3.index = i;
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(id3, s_ElmosAnime, -1.0f);
        math::Vec3 pos(elmosPlace->x, elmosPlace->y, elmosPlace->z);
        wld::fld::nannpc::g_Work.table[i].paper->alpha = 0.0f;
        wld::fld::nannpc::g_Work.table[i].pos = pos * 0.1f + s_BasePos;
        wld::fld::nannpc::g_Work.table[i].dir = 270.0f;
        wld::fld::nannpc::g_Work.table[i].paper->flags |= 4;
    }
}

/** Lets the Embers of the crowd fade in (updateElmosAlpha). */
static void set_elmosalpha_func() {
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll_count(3)
    for (s32 i = SUIFU_NUM; i < ELMOS_END; i++) {
        wld::fld::nannpc::g_Work.table[i].update = muj_10::updateElmosAlpha;
    }
}

/** The sailors 50 to 93 step back. */
static void suifu_stepping_back() {
    for (s32 i = STEPPING_BACK_START; i < SUIFU_NUM; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = muj_10::updateSteppingBack;
        npc->mode = 0;
    }
    as::Context::current()->done();
}

/** The script API of namespace `muj_10`. */
static as::RegisterGlobalFunction s_suifu_option_init_func("muj_10", asFUNCTION(suifu_option_init_func), "void suifu_option_init_func()");
static as::RegisterGlobalFunction s_suifu_option_func("muj_10", asFUNCTION(suifu_option_func), "void suifu_option_func(as_f32 ypos)");
static as::RegisterGlobalFunction s_nannpc_senin_event_init("muj_10", asFUNCTION(nannpc_senin_event_init), "void nannpc_senin_event_init()");
static as::RegisterGlobalFunction s_set_elmosalpha_func("muj_10", asFUNCTION(set_elmosalpha_func), "void set_elmosalpha_func()");
static as::RegisterGlobalFunction s_suifu_stepping_back("muj_10", asFUNCTION(suifu_stepping_back), "void suifu_stepping_back()");

namespace badgeshop {

/** The two-bit number of badge `index` in a stock table. */
s32 GetKindAt(const u8* bits, s32 index) {
    s32 slot = index & 3;
    s32 shift = slot * 2;
    u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
    return (bits[(s16)index / 4] & mask) >> shift;
}

/**
 * The price of badge `item` at the bunny Boo's: from the first of his five tables (his own goods and those of the
 * four casino cards) that has it, else two thirds of the item's own price, rounded up.
 */
// FAKE: always_inline: ui::hud::OpenSelectWindow has it built in, which the compiler does not do by itself.
__attribute__((always_inline)) s32 GetBteresaPrice(s32 item) {
    s32 price = wld::fld::data::GetShopPrice("badge_bteresa_table", item);
    if (price <= 0) {
        price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_special", item);
    }
    if (price <= 0) {
        price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_silver", item);
    }
    if (price <= 0) {
        price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_gold", item);
    }
    if (price <= 0) {
        price = wld::fld::data::GetShopPrice("badge_bteresa_table_card_platinum", item);
    }
    if (price <= 0) {
        const wld::fld::item::ItemData* items = static_cast<const wld::fld::item::ItemData*>(
            ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
        price = (static_cast<u32>(items[item].price) * 2 + 2) / 3;
    }
    return price;
}

}  // namespace badgeshop
