// The script namespace `badgeshop`.

// FAKE: ItemHandle copies keep the base vtable store (include/wld/fld/item/item.h).
#define TTYD_ITEM_HANDLE_COPY_DEFERRED
// FAKE: HandleBase's destructor is inline in this unit (include/util/handle.h), as main's was: with it
// visibly empty, name_disp_all's std::function deleting destructor drops its vptr store (docs/FAKES.md).
#define TTYD_HANDLE_BASE_DTOR_INLINE

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "fake.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "shop/shop.h"
#include "sys/proc/proc.h"
#include "ui/hud/balloon.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace badgeshop {

// The badges on sale, as the shop's undecompiled code keeps them: two bits per badge (512 of
// them), four to a byte, in tables of 0x80 bytes.
// FIXME: this is pouch::BadgeShopWork (PouchData::badgeShopWork) seen through g_Data.
struct Data {
    u8 pad_0[0x80];
    u8 throwKinds[0x80];        // 0x80: the thrown items on sale and how many of each
    u8 starmaniacKinds[0x80];   // 0x100
    u8 bottakuruZaiko[0x80];    // 0x180
    u8 bunnyTeresaKinds[0x80];  // 0x200
    u8 pad_280[0x480 - 0x280];
    // The special badges in stock (BadgeShopWork::badgeSpecialSu); GetBargainKind compares with it.
    s32 bargainKindNum;         // 0x480
};

// The shop's data while it runs.
extern Data* g_Data;

// How many kinds the Bottakuru (the badge seller of Rogueport) has (0x71009bb4d0).
s32 GetBottakuruKinds();
void UpdateSpecialTable();
void UpdateBottakuruTable();

// The two bits of badge `index` in `bits`.
inline s32 GetKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    s32 shift = slot * 2;
    u16 mask = static_cast<u16>(0x00c00030000c0003ULL >> (slot * 16));
    return (bits[(s16)index / 4] & mask) >> shift;
}

// An item as the badge stock functions take it: its id, with the value tag of a string.
struct ItemKey {
    s32 type;  // ITEM_KEY_STRING
    const char* id;
};
const s32 ITEM_KEY_STRING = -260000000;

// The stock changes of each seller (0x71009ba220 onward; not decompiled yet).
void ThrowInc(const ItemKey& item);
void ThrowDec(const ItemKey& item);
void SpecialInc(const ItemKey& item);
void SpecialDec(const ItemKey& item);
void StarmaniacInc(const ItemKey& item);
void StarmaniacDec(const ItemKey& item);
void BottakuruInc(const ItemKey& item);
void BottakuruDec(const ItemKey& item);
void BunnyTeresaInc(const ItemKey& item);
void BunnyTeresaDec(const ItemKey& item);
// How many of the special badge `item` are in stock (0x71009bb5b0; not decompiled yet).
s32 GetSpecialZaikoCount(const ItemKey& item);

// The number of goods of the badge shop (its price units "Unit_Price0" to "Unit_Price4").
const s32 GOODS_MAX = 5;

// The badge shop in use (0x71025ad890; 0xf8 bytes). Only what the natives use is mapped.
struct ShopWork {
    u16 flags;                  // 0x00
    // Bit 0 of each is set once the goods is sold (GetBargainZaikoCount counts the others).
    u16 soldOut[GOODS_MAX];     // 0x02
    s32 prices[GOODS_MAX];      // 0x0c: the price each price unit shows
    s32 goodsCount;             // 0x20
    u8 pad_24[0x28 - 0x24];
    // The item table index of each goods (PouchData::badgeShopWork.badgeTableBargain).
    const pouch::BadgeBargain* goodsItems;  // 0x28
    // The counter entries of the name, list and point windows (WIN_NAME, WIN_LIST, WIN_POINT).
    s32 windows[3];             // 0x30
    u8 pad_3c[0xb0 - 0x3c];
    as::string buyItem;         // 0xb0 (SetBuyItem)
    s32 selected;               // 0xc8: -1 after Setup
    s32 cursor;                 // 0xcc: the goods the cursor is on, -1 after Setup
    u8 pad_d0[0xd4 - 0xd0];
    s32 pointShown;             // 0xd4: the shop points the point window shows, eased to the pouch's
    as::Handle<as::Context> mainEvt;  // 0xd8
    bool layoutOpen = false;    // 0xf0: Setup sets it; UIStart and UIEnd do nothing without it
};

// The size of the price balloon of each goods (0x71025ad870) and where it sits from the goods'
// shelf locator (0x71025ad880).
static math::Vec3 s_BalloonSize(2.5f, 3.0f, 1.25f);
static math::Vec3 s_BalloonOffset(0.0f, 0.0f, 3.0f);

// Its destructor (0x7100675178) is registered with atexit by the unit's initialiser.
static ShopWork s_Work;

// The data of the goods the cursor is on.
inline const wld::fld::item::ItemData* CurrentGoods() {
    s32 index = s_Work.goodsItems[s_Work.cursor].itemNo;
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table != nullptr ? &table[index] : nullptr;
}

}  // namespace badgeshop

using badgeshop::ItemKey;
using badgeshop::s_Work;

// 0x71006751a0
static void ThrowInc(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::ThrowInc(key);
    as::Context::current()->done();
}

// 0x7100675280
static void ThrowDec(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::ThrowDec(key);
    as::Context::current()->done();
}

// 0x7100675360
static void SpecialInc(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::SpecialInc(key);
    as::Context::current()->done();
}

// 0x7100675440
static void SpecialDec(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::SpecialDec(key);
    as::Context::current()->done();
}

// 0x7100675520
static void StarmaniacInc(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::StarmaniacInc(key);
    as::Context::current()->done();
}

// 0x7100675600
static void StarmaniacDec(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::StarmaniacDec(key);
    as::Context::current()->done();
}

// 0x71006756e0
static void BottakuruInc(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::BottakuruInc(key);
    as::Context::current()->done();
}

// 0x71006757c0
static void BottakuruDec(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::BottakuruDec(key);
    as::Context::current()->done();
}

// 0x7100675890
static void BunnyTeresaInc(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::BunnyTeresaInc(key);
    as::Context::current()->done();
}

// 0x7100675970
static void BunnyTeresaDec(as::string item_id) {
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    badgeshop::BunnyTeresaDec(key);
    as::Context::current()->done();
}

// FAKE: a unit-local copy of badgeshop::GetKind returning u16 (shift declared before mask). The u16 result
// reaches the caller as a zext, so InstCombine puts `count` first in the add, and the switch becomes its
// lookup late with the shift map first; with the shared GetKind the add operands come out swapped
// (docs/FAKES.md).
static inline u16 GetThrowKind(const u8* bits, s32 index) {
    s32 slot = index & 3;
    s32 shift;
    u16 mask;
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
    return (bits[(s16)index / 4] & mask) >> shift;
}

// 0x7100675a50
static s32 GetThrowKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        count += GetThrowKind(badgeshop::g_Data->throwKinds, i);
    }
    return count;
}

static s32 GetBottakuruKindCount() {
    as::Context::current()->done();
    return badgeshop::GetBottakuruKinds();
}

// 0x7100675c10
static s32 GetBottakuruZaikoKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->bottakuruZaiko, i) != 0) {
            count++;
        }
    }
    return count;
}

// 0x7100675d20
static s32 GetBunnyTeresaKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->bunnyTeresaKinds, i) != 0) {
            count++;
        }
    }
    return count;
}

// 0x7100675e30
static s32 GetStarmaniacKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        if (badgeshop::GetKind(badgeshop::g_Data->starmaniacKinds, i) != 0) {
            count++;
        }
    }
    return count;
}

// 0x7100675f40
static s32 GetSpecialZaikoCount(as::string item_id) {
    as::Context::current()->done();
    const char* name = item_id.c_str();
    ItemKey key = {badgeshop::ITEM_KEY_STRING, name};
    return badgeshop::GetSpecialZaikoCount(key);
}

// The goods not sold yet.
// 0x7100676020
static s32 GetBargainZaikoCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s32 i = 0; i < s_Work.goodsCount; i++) {
        count += ~s_Work.soldOut[i] & 1;
    }
    return count;
}

// What the work variable of GetBargainKind points at.
// FIXME: its type is not known; only its s32 at 0x28 is read.
struct BargainWork {
    u8 pad_0[0x28];
    s32 kind;  // 0x28
};

// Whether the kind `work` points at is past the special badges in stock.
// 0x7100676150
static bool GetBargainKind(const as::Variable& work) {
    as::Context::current()->done();
    const BargainWork* bargain = static_cast<const BargainWork*>(work.getPointer());
    return bargain->kind >= badgeshop::g_Data->bargainKindNum;
}

// The name, id, price and BP of the goods the cursor is on.
// 0x7100676220
static void GetSelectValue(as::string& name, as::string& item_no, s32& bargain_price, s32& need_bp) {
    name = badgeshop::CurrentGoods()->labelName;
    item_no = badgeshop::CurrentGoods()->id;
    bargain_price = badgeshop::CurrentGoods()->bargainPrice;
    need_bp = badgeshop::CurrentGoods()->needBp;
    as::Context::current()->done();
}

// 0x7100676430
static void SetBuyItem(const as::string& item_id) {
    s_Work.buyItem = item_id;
    as::Context::current()->done();
}

// The shop's windows (their counter entries' callbacks).
static void NameWinDisp(shop::WinEntry* win);
static void ListWinMain(shop::WinEntry* win);
static void ListWinDisp(shop::WinEntry* win);
static void PointWinDisp(shop::WinEntry* win);

namespace ui {
namespace hud {
// Hidden: main reaches it directly (adrp/ldrb), as from its own unit.
extern __attribute__((visibility("hidden"))) bool g_CounterReady;
}  // namespace hud
}  // namespace ui

// Opens a window of `desc` in the first free counter entry: its index.
static s32 OpenWindow(const ui::hud::CounterDesc* desc) {
    // FAKE: the flag read as a byte compared with 1 (main's cmp #1), as OpenCounter (docs/FAKES.md).
    ui::hud::CounterEntry* entry = ui::hud::g_CounterEntries;
    s32 count = *reinterpret_cast<const u8*>(&ui::hud::g_CounterReady) == 1 ? ui::hud::COUNTER_ENTRY_COUNT : 0;
    s32 index = 0;
    // FAKE: loop pragma (docs/FAKES.md): main keeps this search a loop unrolled twice; clang would
    // unroll it fully and then keep the caller's loop over the windows rolled.
#pragma clang loop unroll_count(2)
    for (; index < count; index++, entry++) {
        if (!(entry->flags & ui::hud::COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    entry->flags = ui::hud::COUNTER_ENTRY_ACTIVE;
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

// Layer::show() and Layer::hide(), written out for name_disp_all.
// FAKE (docs/FAKES.md): FAKE_NEW_BLOCK keeps the end of the loop and the scissor tests in two blocks until the
// registers are given out; without it the reload of the price has no better place than a block later.
static inline void ShowLayer(ui::Layer* layer) {
    for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    FAKE_NEW_BLOCK();
    if (layer->m_ScissorTop != nullptr) {
        layer->m_ScissorTop->m_Flags &= ~ui::Layer::OBJECT_DIRTY;
    }
    if (layer->m_ScissorBottom != nullptr) {
        layer->m_ScissorBottom->m_Flags &= ~ui::Layer::OBJECT_DIRTY;
    }
}

static inline void HideLayer(ui::Layer* layer) {
    for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
        part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    }
    FAKE_NEW_BLOCK();
    if (layer->m_ScissorTop != nullptr) {
        layer->m_ScissorTop->m_Flags |= ui::Layer::OBJECT_DIRTY;
    }
    if (layer->m_ScissorBottom != nullptr) {
        layer->m_ScissorBottom->m_Flags |= ui::Layer::OBJECT_DIRTY;
    }
}

// The item in the slot of `handle`, or null. The slot is known to be taken: no test for an empty handle.
// FAKE (docs/FAKES.md): outside the anonymous namespace. There, argument promotion moves the read of the
// handle's serial number in front of the slot's; main reads the slot's address first and the object last.
inline wld::fld::item::Item* GetSlotItem(const wld::fld::item::ItemHandle& handle) {
    u32 index = handle.m_Index;
    const util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][index];
    bool isAlive = slot.serial == handle.m_Serial;
    util::HandlePtr* object = slot.object;
    return isAlive ? static_cast<wld::fld::item::Item*>(object) : nullptr;
}

namespace {

void SetPriceText(ui::Layer* layer, s32 price);

// Whether a renderer entry is called `name` (a named predicate: a lambda here would take the
// closure number of name_disp_all's own lambda).
struct IsNamed {
    const char* name;
    bool operator()(const gfx::Renderer::Entry& entry) const { return std::strcmp(entry.m_Name, name) == 0; }
};

// Shows the price unit "Unit_Price<i>" over each goods not sold, bound to its item "bdg<i>".
// 0x71006787c0
void name_disp_all() {
    for (s64 i = 0; i < s_Work.goodsCount; i++) {
        char name[0x20];
        std::sprintf(name, "bdg%d", static_cast<s32>(i));
        wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
        if (item.get() == nullptr) {
            continue;
        }
        u8 show = ~s_Work.soldOut[i] & 1;
        math::Vec3 pos = item.get()->m_Position;
        pos.set_y(pos.get_y() + 2.0f);
        gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
        math::Mtx43 view = camera->m_ViewMtx;
        math::Mtx44 proj = camera->m_ProjMtx;
        s32 price = s_Work.prices[i];
        math::Vec3 screen;
        screen = proj.TransformCoord(view.Transform(pos));
        screen = math::Vec3(screen.get_x() * 960.0f, screen.get_y() * 540.0f, -210.0f);
        std::string unit = std::move(std::to_string(static_cast<s32>(i)).insert(0, "Unit_Price"));
        ui::Layer* layer = ui::g_Manager->findBind(unit.c_str());
        if (layer != nullptr) {
            if (!layer->m_Parts.empty()) {
                if (show) {
                    ShowLayer(layer);
                } else {
                    HideLayer(layer);
                }
                if (layer->m_Model != nullptr) {
                    layer->m_Model->m_Translate = (GetSlotItem(item)->m_Position + math::Vec3(0.0f, 2.0f, 0.0f))._v;
                }
                layer->playAnim("Unit_Price_In", 0, false, false, false);
                SetPriceText(layer, price);
            }
            continue;
        }
        layer = ui::g_Manager->addBind(unit.c_str());
        ui::SceneNode* root = ui::g_SceneNodes->m_First;
        while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
            root = root->m_Next;
        }
        std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
        std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(scenes.begin(), scenes.end(), IsNamed{"fldScene3d"});
        gfx::SceneObj* scene = nullptr;
        if (it != scenes.end() && it->m_Obj != nullptr) {
            scene = dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
        }
        layer->setup("Unit_Price", root, scene);
        s32 idx = static_cast<s32>(i);
        std::function<void()> follow = [layer, screen, price, item, idx, show]() {
            // 0x7100679a18
            for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
                part->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
            }
            for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
                part->m_Obj->m_RenderPass = gfx::models::DefaultObj::RENDER_PASS_LDR;
            }
            if (show) {
                layer->show();
            } else {
                layer->hide();
            }
            if (ui::BindModel* model = layer->m_Model) {
                model->m_Obj->m_Srt->setBillboardType(1);
                model->m_Obj->m_Srt->setBillboard(::g_Wld->m_GfxObj->getCamera3d());
            }
            // The item's position is read before the model test (main's get() has no null paths:
            // the read derefs it on every path; ldr q0 is sunk below the test only in the back end).
            float32x4_t pos = vsetq_lane_f32(0.0f, item.get()->m_Position._v, 3);
            ui::Layer* l = layer;
            ui::BindModel* m = l->m_Model;
            // FAKE (as shop's $_1), so GVN cannot forward the tested null into the scale
            // store and drop the test; __builtin_annotation avoids INLINEASM scheduling effects.
            l = reinterpret_cast<ui::Layer*>(__builtin_annotation(reinterpret_cast<uintptr_t>(l), "fake"));
            if (m != nullptr) {
                m->m_Translate = pos;
                l = layer;
            }
            float32x4_t scale = {0.0225f, 0.0225f, 0.0225f, 0.0f};
            l->m_Model->m_Scale = scale;
            layer->playAnim("Unit_Price_In", 0, false, false, false);
            SetPriceText(layer, price);
        };
        layer->setOnLoaded(follow);
    }
}

// Prints `length` units of `text` from the writer's cursor, through a copy of its base writer.
inline void PrintPriceText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

// Writes `price` with the message "Shop_00" into the "Txt_Price" pane of `layer`.
// 0x7100679500
// FAKE: noinline (docs/FAKES.md).
__attribute__((noinline)) void SetPriceText(ui::Layer* layer, s32 price) {
    msg::pm2::InsertValues values;
    values.values[0] = price;
    char16_t buf[0x40];
    size_t length = msg::pm2::ExpandText(values, buf, 0x80, "Shop_00");
    ui::UI* ui = layer->findUI(layer->m_Model, "Txt_Price");
    msg::TextWriter writer(*ui->m_TextPane.get()->m_Writer.get());
    writer.StartPrint();
    writer.resetCursor();
    msg::SetTextStyle(&writer, "Shop_00");
    PrintPriceText(&writer, buf, static_cast<s32>(length));
    writer.EndPrint();
}

}  // namespace

// Sets up the badge shop of gor_01: the goods of the pouch's bargain list on the shelf of the
// map object "Mobj_gor_01_ShopBadge", each with its price balloon ("BB_badgeshp%d").
// 0x71006764f0
static void Setup() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if ((pouch->badgeShopWork.badgeTableFlag & 1) != 0) {
        badgeshop::UpdateSpecialTable();
        badgeshop::UpdateBottakuruTable();
        pouch = pouch::g_PouchData;
        pouch->badgeShopWork.badgeTableFlag &= ~1;
    }
    s_Work.flags = 0;
    s_Work.selected = -1;
    s_Work.cursor = -1;
    s_Work.goodsItems = pouch->badgeShopWork.badgeTableBargain;
    s_Work.goodsCount = 0;
    s_Work.layoutOpen = true;

    wld::fld::mobj::Mobj* shelf = nullptr;
    for (auto it = wld::fld::g_Manager->m_MobjManager->m_ChrList.begin();
         it != wld::fld::g_Manager->m_MobjManager->m_ChrList.end(); ++it) {
        if (std::strcmp(it->m_Name, "Mobj_gor_01_ShopBadge") == 0) {
            shelf = wld::chr::DynamicCast<wld::fld::mobj::Mobj>(&*it);
            break;
        }
    }
    if (shelf != nullptr) {
        gfx::models::DefaultObj* obj = shelf->m_ModelLoads.m_Model->getCurrentObj();
        if (obj != nullptr) {
            wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
            for (s32 i = 0; i < badgeshop::GOODS_MAX; i++) {
                s32 itemNo = s_Work.goodsItems[i].itemNo;
                if (itemNo == 0) {
                    continue;
                }
                const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
                    ::g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
                const wld::fld::item::ItemData* data = table != nullptr ? &table[itemNo] : nullptr;

                char name[0x20];
                std::sprintf(name, "Lct_BadgeItem_%02d", i + 1);
                s32 bone = gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, name);
                float32x4x4_t world = obj->m_Locators->m_Skeleton->GetWorldMtxArray()[bone]._m;
                std::sprintf(name, "bdg%d", i);

                // The entry's defaults are SetupParam's own (one guarded zero position, as main).
                wld::fld::item::SetupParam param;
                // Main stores `gmap` in the first field of SetupParam (unmapped: pad_0; the
                // header change is queued).
                std::memcpy(param.pad_0, &gmap, sizeof(gmap));
                param.entryKind = 1;
                param.name = name;
                param.itemId = data->id;
                param.pos = math::Vec3(world.val[3]);
                param.noTypeSetup = true;
                wld::fld::item::Item* item = wld::fld::g_Manager->m_ItemManager->entry(&param).get();
                // FAKE: main keeps get()'s null paths; without the barrier the first store through the
                // item drops them (docs/FAKES.md).
                FAKE_BARRIER();
                item->m_GetEventType = 2;
                item->m_StateManager->change(static_cast<wld::fld::item::ItemStateId>(8));
                item->m_StatusFlags &= ~0x10000;
                item->m_ItemFlags |= 0x40;
                item->show();
                item->setCheckToHitMap(false);

                {
                    math::Vec3 size = badgeshop::s_BalloonSize;
                    math::Vec3 offset = badgeshop::s_BalloonOffset;
                    char balloon[0x20];
                    std::sprintf(balloon, "BB_badgeshp%d", i);
                    math::Mtx43 mtx(world);
                    wld::fld::g_Manager->m_ColManager->addBoundingBox(balloon, mtx.Transform(offset), size,
                                                                      math::Mtx43(mtx), "", "");
                }

                s_Work.soldOut[i] = 0;
                std::string flag = std::move(std::to_string(i).insert(0, "GSWF_EVT_BADGESHOP_SOLDOUT_"));
                if (pouch::g_Switch->getGswf(flag.c_str())) {
                    s_Work.soldOut[i] |= 1;
                }
                if (s_Work.soldOut[i] & 1) {
                    item->hide();
                }
                s_Work.prices[i] = data->bargainPrice;
                s_Work.goodsCount++;
            }
        }
    }

    // Not const: main loads each window's rectangle from the table (a const one is folded).
    static ui::hud::CounterDesc s_WindowDescs[3] = {
        {2, 0, 8, {-150, 120, 300, 50}, 0xffffa42b, nullptr,
         reinterpret_cast<void (*)(ui::hud::CounterEntry*)>(NameWinDisp)},
        {2, 0, 8, {-240, -130, 500, 80}, 0xfff0f0f0,
         reinterpret_cast<void (*)(ui::hud::CounterEntry*)>(ListWinMain),
         reinterpret_cast<void (*)(ui::hud::CounterEntry*)>(ListWinDisp)},
        {2, 0, 8, {-250, -130, 150, 45}, 0xfff0f0f0, nullptr,
         reinterpret_cast<void (*)(ui::hud::CounterEntry*)>(PointWinDisp)},
    };
    for (s32 i = 0; i < 3; i++) {
        s_Work.windows[i] = OpenWindow(&s_WindowDescs[i]);
    }

    ui::Layer* layer = ui::g_Manager->addBind("Shop_Normal");
    ui::SceneNode* root = ui::g_SceneNodes->m_First;
    while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
        root = root->m_Next;
    }
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(scenes.begin(), scenes.end(), IsNamed{"fldScene2d"});
    gfx::SceneObj* scene = nullptr;
    if (it != scenes.end() && it->m_Obj != nullptr) {
        scene = dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    layer->setup("Shop_Normal", root, scene);
    layer->setOnLoaded([layer]() {
        // 0x7100677ddc
        if (layer->m_Model != nullptr) {
            float32x4_t pos = {0.0f, 0.0f, -210.0f, 0.0f};
            layer->m_Model->m_Translate = pos;
        }
        layer->hide();
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Token", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
    });
    as::Context::current()->done();
}

namespace {
void name_disp_all();
}  // namespace
static void ShopMain();

// Shows the shop's layout and starts its process.
// 0x7100676f90
static void UIStart() {
    if (s_Work.layoutOpen) {
        if (pouch::g_PouchData->side == 0) {
            ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & ~0x8) | 0x404;
            ui::hud::g_StatusWork.stayFrames = 1.0f;
        }
        ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
        if (layer != nullptr) {
            layer->show();
            layer->playAnim("Shop_Normal_Name_Hide", 0, false, false, false);
            layer->playAnim("Shop_Normal_Layout_TokenOff", 1, false, false, false);
            layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Hide", 0, false, false, false);
            layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_Hide", 0, false, false, false);
            layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
            name_disp_all();
        }
        sys::proc::g_Manager->CreateFunctionChild("ShopMain", 0, ShopMain);
    }
    as::Context::current()->done();
}

// Hides the price units and the shop's layout and ends its process.
// 0x71006771d0
static void UIEnd() {
    if (!s_Work.layoutOpen) {
        as::Context::current()->done();
        return;
    }
    if (pouch::g_PouchData->side == 0) {
        ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & ~0x404) | 0x8;
    }
    if (ui::g_Manager->findBind("Shop_Normal") != nullptr) {
        for (s32 i = 0; i < badgeshop::GOODS_MAX; i++) {
            std::string name = std::move(std::to_string(i).insert(0, "Unit_Price"));
            ui::Layer* price = ui::g_Manager->findBind(name.c_str());
            if (price != nullptr && !price->m_Parts.empty()) {
                price->playAnim("Unit_Price_Out", 0, false, false, false);
            }
        }
    }
    if (sys::proc::Proc* proc = sys::proc::g_Manager->find("ShopMain")) {
        sys::proc::g_Manager->release(proc);
    }
    as::Context::current()->done();
}

// The name window: the name of the goods the cursor is on.
// 0x71006778b0
static void NameWinDisp(shop::WinEntry* win) {
    const char* name = badgeshop::CurrentGoods()->labelName;
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr) {
        layer->setText("Txt_Name", "Shop_01", name, nullptr, nullptr, nullptr);
    }
}

// The list window: the page keys move its first row by two.
// 0x7100677960
static void ListWinMain(shop::WinEntry* win) {
    if ((win->flags & shop::WIN_ENTRY_CLOSING) != 0) {
        return;
    }
    if (win->help.empty()) {
        win->count = 1;
        return;
    }
    if (win->count <= 2) {
        return;
    }
    u32 trigger = pouch::g_PouchData->stickTrigger;
    s32 cursor;
    if ((trigger & 0x100000) != 0) {
        cursor = win->cursor - 2 < 0 ? 0 : win->cursor - 2;
    } else if ((trigger & 0x200000) != 0) {
        if (static_cast<s32>((win->count + 1u) / 2 - 1) <= (win->cursor + 1) / 2) {
            return;
        }
        cursor = win->cursor + 2;
    } else {
        return;
    }
    win->cursor = cursor;
}

// The help text, as UTF-8 (0x7102604890).
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];
namespace msg {
namespace pm2 {
// Puts message `label` as UTF-8 into g_HelpText, or empties it for none (src/unknown/710096db60.cpp).
void SetHelpText(const char* label);
}  // namespace pm2
}  // namespace msg

// The list window's display: the help of the goods, and the explanation window with its BP.
// 0x7100677a00
static void ListWinDisp(shop::WinEntry* win) {
    const wld::fld::item::ItemData* data = badgeshop::CurrentGoods();
    msg::pm2::SetHelpText(data->contentsLabel);
    win->help.assign(g_HelpText);
    ui::hud::Explain* explain = ui::g_Manager->m_Explain;
    if (explain != nullptr && !explain->m_Ending) {
        // The badges (item kinds 13 to 18) show the BP they need.
        explain->m_NeedBp = static_cast<u32>(data->kind - 13) < 6 ? data->needBp : -1;
        explain->m_ShowHands = true;
        explain->m_ShowShine = false;
        explain->setTexts(data, data->contentsLabel, "", "");
        explain->updateTexts();
    }
}

// A function-local copy of the identity matrix, set up on first use.
static inline const nn::util::MatrixRowMajor4x3fType& IdentityMatrix() {
    static const nn::util::MatrixRowMajor4x3fType identity = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    return identity;
}

// The point window: the shop points shown run to the pouch's, by one or a tenth of the way.
// 0x7100677b50
static void PointWinDisp(shop::WinEntry* win) {
    if ((win->flags & shop::WIN_ENTRY_CLOSING) != 0) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    // The identity matrix's function-local static is set up at each of three places in main
    // (unused here).
    IdentityMatrix();
    IdentityMatrix();
    IdentityMatrix();
    s32 diff = pouch->shopPoint - s_Work.pointShown;
    if (diff != 0) {
        bool far = static_cast<u32>(diff + 9) > 18;
        s32 step = s_Work.pointShown < pouch->shopPoint ? 1 : -1;
        if (far) {
            step = diff / 10;
        }
        s_Work.pointShown += step;
    }
}


// Opens or closes one of the HUD's counter windows, if it is in use (as src/ui/hud/win_item.cpp).
static inline void OpenCounterEntry(s32 index) {
    ui::hud::CounterEntry& entry = ui::hud::g_CounterEntries[index];
    if (entry.flags & ui::hud::COUNTER_ENTRY_ACTIVE) {
        entry.state = ui::hud::COUNTER_STATE_OPEN;
        entry.timer = 0;
        entry.param = 0;
        entry.text.clear();
    }
}

static inline void CloseCounterEntry(s32 index) {
    ui::hud::CounterEntry& entry = ui::hud::g_CounterEntries[index];
    if (entry.flags & ui::hud::COUNTER_ENTRY_ACTIVE) {
        entry.state = ui::hud::COUNTER_STATE_CLOSE;
        entry.timer = 0;
    }
}

// FAKE: the body of as::Manager::findScript, which main inlines into ShopMain's purchase (the
// badge box's lookup calls it); the manager's own is kept out of line for its other callers
// (src/as/context.cpp; as src/wld/fld/party/party.cpp).
static inline as::ScriptHandle FindScript(as::Manager* manager, const char* name) {
    if (name != nullptr && name[0] != '\0') {
        manager->m_ScriptMutex.Lock();
        for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                manager->m_ScriptMutex.Unlock();
                return as::ScriptHandle(script);
            }
        }
        manager->m_ScriptMutex.Unlock();
    }
    return as::ScriptHandle();
}

// The balloon over the goods `index` (an item "bdg%d"), with the cursor's sound. In a function of
// its own (inlined): the default owner handle and the Fade are by-value arguments, which share
// stack slots with ShopMain's locals only through the inliner's lifetime markers.
static void OpenItemBalloon(s32 index) {
    math::Vec3 pos = math::Vec3Static::Zero();
    char name[0x20];
    std::sprintf(name, "bdg%d", index);
    if (wld::fld::item::Item* p = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle()).get()) {
        pos = p->m_Position;
    }
    pos.set_y(pos.get_y() + 3.6f);
    // The two positions are temporaries of the call (made after the balloon is read, as in main).
    ui::g_Manager->m_Balloon->open("Balloon_A", "ActionBalloon_buy",
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)),
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)));
    ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
    balloon->m_Flag90 = true;
    balloon->m_Pos1 = pos;
    snd::se::Play("", "SE_SYS_Shop_Info_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
}

// The same over the badge box, without the sound.
static void OpenBoxBalloon() {
    math::Vec3 pos = math::Vec3Static::Zero();
    if (wld::fld::mobj::Mobj* p = wld::fld::mobj::GetHandle("Mobj_BoxBadgeA", wld::fld::mobj::MobjHandle()).get()) {
        pos = p->m_Position;
    }
    pos.set_y(pos.get_y() + 3.6f);
    // The two positions are temporaries of the call (made after the balloon is read, as in main).
    ui::g_Manager->m_Balloon->open("Balloon_A", "ActionBalloon_access",
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)),
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)));
    ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
    balloon->m_Flag90 = true;
    balloon->m_Pos1 = pos;
}

// The shop's process while its layout is open: the balloons over the goods Mario stands at,
// the badge box ("Mobj_BoxBadgeA", badgeshop::badge_box_evt) and the purchase
// (badgeshop::buy_evt, "shop_buy").
// 0x7100678670
static void ShopMain() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr || mario->m_HitObj == nullptr) {
        return;
    }

    s32 found = -1;
    if (mario->m_StatusFlags & wld::chr::STATUS_GROUND) {
        math::Vec3 pos = mario->m_Position;
        for (s32 i = -1; i < s_Work.goodsCount; i++) {
            char name[0x20] = "BB_BadgeBox";
            if (i >= 0) {
                std::sprintf(name, "BB_badgeshp%d", i);
            }
            if (wld::fld::g_Manager->m_ColManager->isContainBoundingBox(name, pos, 0.0f)) {
                found = (i == -1) ? -2 : i;
                break;
            }
        }
    }

    // No access while the player cannot take one: the shell's time runs, or Mario is stopped
    // (the goods he stands at is then kept).
    bool noAccess = false;
    bool access = wld::fld::g_Manager->m_PlayerManager->m_Param->canAccess(0);
    wld::fld::player::Manager* players = wld::fld::g_Manager->m_PlayerManager;
    if (access) {
        // FAKE: keeps the settings' two loads (here for m_Unk13c, below for m_ShellTime) from being
        // hoisted into one above the test (SimplifyCFG).
        FAKE_BARRIER();
    } else {
        if (players->m_Param->m_ShellTime > 0.0f) {
            noAccess = true;
        } else if (mario->m_StopWait->isStop()) {
            noAccess = true;
        } else {
            found = -1;
        }
    }
    s32 nextCursor = players->m_Param->m_Unk13c ? -1 : found;
    bool stopped = mario->m_StopWait->isStop();
    if (stopped) {
        noAccess = true;
    }
    s32 prevCursor = s_Work.selected;

    // The purchase: its end is waited for, or it is started with A. `cur` is the goods the balloon is
    // over: as just chosen when nothing was started, else read back (main reads it in one place).
    s32 cur;
    do {
        if (s_Work.flags & 2) {
            as::Context* ctx = s_Work.mainEvt.get();
            if (ctx == nullptr || ctx->m_State != 1) {
                s_Work.flags &= ~2u;
                if (s_Work.buyItem != "ITEM_NULL") {
                    s_Work.soldOut[s_Work.cursor] |= 1;
                    std::string gswf = "GSWF_EVT_BADGESHOP_SOLDOUT_" + std::to_string(s_Work.cursor);
                    pouch::g_Switch->setGswf(gswf.c_str(), true);
                }
                mario->m_StopWait->restart(mario, "Shop", false);
            }
        } else {
            u32 trig = pouch::g_PouchData->buttonTrigger;
            if (!noAccess && nextCursor >= 0 && nextCursor < s_Work.goodsCount && !(s_Work.soldOut[nextCursor] & 1)) {
                s_Work.selected = nextCursor;
                s_Work.cursor = nextCursor;
            } else if (!noAccess && nextCursor == -2) {
                s_Work.selected = -2;
            } else {
                s_Work.selected = -1;
            }
            cur = s_Work.selected;
            if (cur == -1 || stopped || !(trig & 0x100u)) {
                break;
            }
            mario->m_StopWait->requestStop(mario, "Shop", as::ContextHandle(), true, true, 0, true, true, false, true);
            if (s_Work.selected >= 0) {
                as::Manager* manager = as::g_Manager;
                s_Work.mainEvt = manager->createNamedContext("shop_buy", FindScript(manager, "evt_badgeshop"), "void badgeshop::buy_evt()", 0, 0x8000, 2);
            } else if (s_Work.selected == -2) {
                as::Manager* manager = as::g_Manager;
                s_Work.mainEvt = manager->createNamedContext("shop_buy", manager->findScript("evt_badgeshop"), "void badgeshop::badge_box_evt()", 0, 0x8000, 2);
            }
            s_Work.selected = -1;
            s_Work.flags |= 2u;
            s_Work.buyItem = "ITEM_NULL";
            // FAKE: something after the call in its block (docs/FAKES.md): the string's address is then
            // set up before buyItem's, as in main.
            FAKE_BARRIER();
        }
        cur = s_Work.selected;
    } while (false);

    // The balloon over the goods (or the badge box) Mario stands at.
    if (prevCursor != cur) {
        if (cur >= 0) {
            OpenItemBalloon(cur);
        } else if (cur == -2) {
            OpenBoxBalloon();
        } else {
            ui::g_Manager->m_Balloon->close();
        }
    }

    // The name window and the explanation come in with a goods and go out without one.
    if (prevCursor < 0 && s_Work.selected >= 0) {
        s32 index = s_Work.windows[1];
        ui::hud::CounterEntry& list = ui::hud::g_CounterEntries[index];
        list.param = 0;
        list.text.clear();
        if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
            layer->m_AnimQueue.clear();
            layer->show();
            layer->playAnim("Shop_Normal_Name_In", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Shop_Info_In", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        }
        ui::hud::Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_Ending = false;
        explain->m_Shown = true;
        OpenCounterEntry(s_Work.windows[0]);
        OpenCounterEntry(s_Work.windows[1]);
    } else if (prevCursor >= 0 && s_Work.selected < 0) {
        if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
            layer->playAnim("Shop_Normal_Name_Out", 0, false, false, false);
            if (!(s_Work.flags & 2)) {
                layer->queueAnim("Shop_Normal_Name_Hide", 0);
            }
            if (!(s_Work.flags & 2)) {
                snd::se::Play("", "SE_SYS_Shop_Info_Out", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
            }
        }
        if (!(s_Work.flags & 2)) {
            ui::g_Manager->m_Explain->out(0);
        }
        CloseCounterEntry(s_Work.windows[0]);
        CloseCounterEntry(s_Work.windows[1]);
    }

    if (nextCursor == -1 && !noAccess) {
        ui::g_Manager->m_Explain->out(0);
    }
    // The goods sold stay hidden.
    for (s64 i = 0; i < s_Work.goodsCount; i++) {
        char name[0x20];
        std::sprintf(name, "bdg%d", static_cast<s32>(i));
        wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
        wld::fld::item::Item* p = item.get();
        // FAKE (as in name_disp_all), so the handle's validity tests are not threaded past
        // the sold test.
        p = reinterpret_cast<wld::fld::item::Item*>(__builtin_annotation(reinterpret_cast<uintptr_t>(p), "fake"));
        if ((s_Work.soldOut[i] & 1) && p != nullptr) {
            p->hide();
        }
    }
    name_disp_all();
}

// The script API of namespace `badgeshop`.
static as::RegisterGlobalFunction s_ThrowInc("badgeshop", asFUNCTION(ThrowInc), "void ThrowInc(string item_id)");
static as::RegisterGlobalFunction s_ThrowDec("badgeshop", asFUNCTION(ThrowDec), "void ThrowDec(string item_id)");
static as::RegisterGlobalFunction s_SpecialInc("badgeshop", asFUNCTION(SpecialInc), "void SpecialInc(string item_id)");
static as::RegisterGlobalFunction s_SpecialDec("badgeshop", asFUNCTION(SpecialDec), "void SpecialDec(string item_id)");
static as::RegisterGlobalFunction s_StarmaniacInc("badgeshop", asFUNCTION(StarmaniacInc), "void StarmaniacInc(string item_id)");
static as::RegisterGlobalFunction s_StarmaniacDec("badgeshop", asFUNCTION(StarmaniacDec), "void StarmaniacDec(string item_id)");
static as::RegisterGlobalFunction s_BottakuruInc("badgeshop", asFUNCTION(BottakuruInc), "void BottakuruInc(string item_id)");
static as::RegisterGlobalFunction s_BottakuruDec("badgeshop", asFUNCTION(BottakuruDec), "void BottakuruDec(string item_id)");
static as::RegisterGlobalFunction s_BunnyTeresaInc("badgeshop", asFUNCTION(BunnyTeresaInc), "void BunnyTeresaInc(string item_id)");
static as::RegisterGlobalFunction s_BunnyTeresaDec("badgeshop", asFUNCTION(BunnyTeresaDec), "void BunnyTeresaDec(string item_id)");
static as::RegisterGlobalFunction s_GetThrowKindCount("badgeshop", asFUNCTION(GetThrowKindCount), "as_s32 GetThrowKindCount()");
static as::RegisterGlobalFunction s_GetBottakuruKindCount("badgeshop", asFUNCTION(GetBottakuruKindCount), "as_s32 GetBottakuruKindCount()");
static as::RegisterGlobalFunction s_GetBottakuruZaikoKindCount("badgeshop", asFUNCTION(GetBottakuruZaikoKindCount), "as_s32 GetBottakuruZaikoKindCount()");
static as::RegisterGlobalFunction s_GetBunnyTeresaKindCount("badgeshop", asFUNCTION(GetBunnyTeresaKindCount), "as_s32 GetBunnyTeresaKindCount()");
static as::RegisterGlobalFunction s_GetStarmaniacKindCount("badgeshop", asFUNCTION(GetStarmaniacKindCount), "as_s32 GetStarmaniacKindCount()");
static as::RegisterGlobalFunction s_GetSpecialZaikoCount("badgeshop", asFUNCTION(GetSpecialZaikoCount), "as_s32 GetSpecialZaikoCount(string item_id)");
static as::RegisterGlobalFunction s_GetBargainZaikoCount("badgeshop", asFUNCTION(GetBargainZaikoCount), "as_s32 GetBargainZaikoCount()");
static as::RegisterGlobalFunction s_GetBargainKind("badgeshop", asFUNCTION(GetBargainKind), "as_s32 GetBargainKind(const as::Variable& work)");
static as::RegisterGlobalFunction s_GetSelectValue("badgeshop", asFUNCTION(GetSelectValue), "void GetSelectValue(string& name, string& item_no, int& bargain_price, int& need_bp)");
static as::RegisterGlobalFunction s_SetBuyItem("badgeshop", asFUNCTION(SetBuyItem), "void SetBuyItem(const string& item_id)");
static as::RegisterGlobalFunction s_Setup("badgeshop", asFUNCTION(Setup), "void Setup()");
static as::RegisterGlobalFunction s_UIStart("badgeshop", asFUNCTION(UIStart), "void UIStart()");
static as::RegisterGlobalFunction s_UIEnd("badgeshop", asFUNCTION(UIEnd), "void UIEnd()");
