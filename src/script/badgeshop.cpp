// The script namespace `badgeshop`.

#include <cstdio>
#include <functional>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "gfx/shapes/text_pane.h"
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
#include "wld/fld/item/item.h"
#include "wld/fld/mobj/mobj.h"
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
    u16 mask;
    switch (slot) {
    case 0:
        mask = 0x3;
        break;
    case 1:
        mask = 0xc;
        break;
    case 2:
        mask = 0x30;
        break;
    default:
        mask = 0xc0;
        break;
    }
    return (bits[(s16)index / 4] & mask) >> (slot * 2);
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
    u16 prices[GOODS_MAX];      // 0x0c: the price each price unit shows
    u8 pad_16[0x20 - 0x16];
    s32 goodsCount;             // 0x20
    u8 pad_24[0x28 - 0x24];
    // The item table index of each goods (PouchData::badgeShopWork.badgeTableBargain).
    const pouch::BadgeBargain* goodsItems;  // 0x28
    u8 pad_30[0xb0 - 0x30];
    as::string buyItem;         // 0xb0 (SetBuyItem)
    s32 selected;               // 0xc8: -1 after Setup
    s32 cursor;                 // 0xcc: the goods the cursor is on, -1 after Setup
    u8 pad_d0[0xd4 - 0xd0];
    s32 pointShown;             // 0xd4: the shop points the point window shows, eased to the pouch's
    as::Handle<as::Context> mainEvt;  // 0xd8
    bool layoutOpen;            // 0xf0: Setup sets it; UIStart and UIEnd do nothing without it
    s32 nameWin;                // 0x30 (pad_30)
    s32 listWin;                // 0x34 (pad_30)
};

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

// 0x7100675a50
static s32 GetThrowKindCount() {
    as::Context::current()->done();
    s32 count = 0;
    for (s64 i = 0; i != 0x200; i++) {
        count += badgeshop::GetKind(badgeshop::g_Data->throwKinds, i);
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
    // TODO (0x7100676600-0x7100676ef0): finds the map object "Mobj_gor_01_ShopBadge"; for each
    // goods with an item it takes the shelf locator "Lct_BadgeItem_%02d", enters the item
    // "bdg%d" there (item::Manager, shown and not to be taken), enters its price balloon
    // "BB_badgeshp%d" at the locator moved by the offset at 0x71025ad870 (0x71003de3e4),
    // clears soldOut and names the goods "bdg" + its index; then counts the goods and gives
    // the shop's layout the closing hook below.
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    std::function<void()> onClose = [layer]() {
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
    };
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
        cursor = win->cursor > 1 ? win->cursor - 2 : 0;
    } else if ((trigger & 0x200000) != 0) {
        cursor = win->cursor + 2;
        if (static_cast<s32>((win->count + 1u) / 2 - 1) <= (win->cursor + 1) / 2) {
            return;
        }
    } else {
        return;
    }
    win->cursor = cursor;
}

// The help text, as UTF-8 (0x7102604890).
extern char g_HelpText[0xa00];

// The list window's display: the help of the goods, and the explanation window with its BP.
// 0x7100677a00
static void ListWinDisp(shop::WinEntry* win) {
    const wld::fld::item::ItemData* data = badgeshop::CurrentGoods();
    if (data->contentsLabel == nullptr) {
        g_HelpText[0] = '\0';
    } else {
        u16 text[0x400];
        msg::g_Manager->copyLabelText(text, 0x800, data->contentsLabel, false, false, false);
        nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
    }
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

// The point window: the shop points shown run to the pouch's, by one or a tenth of the way.
// 0x7100677b50
static void PointWinDisp(shop::WinEntry* win) {
    if ((win->flags & shop::WIN_ENTRY_CLOSING) != 0) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    // TODO: three guarded copies of nn::util::MatrixRowMajor4x4f::ConstantIdentity into a
    // function-local static (0x7102505180), unused here (inlined from the window's drawing).
    s32 diff = pouch->shopPoint - s_Work.pointShown;
    if (diff != 0) {
        s32 step = s_Work.pointShown < pouch->shopPoint ? 1 : -1;
        if (static_cast<u32>(diff + 9) > 18) {
            step = diff / 10;
        }
        s_Work.pointShown += step;
    }
}

namespace {

void SetPriceText(ui::Layer* layer, s32 price);

// Shows the price unit "Unit_Price<i>" over each goods not sold, bound to its item "bdg<i>".
// 0x7100677f20
void name_disp_all() {
    for (s64 i = 0; i < s_Work.goodsCount; i++) {
        char name[0x20];
        std::sprintf(name, "bdg%d", static_cast<s32>(i));
        wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
        if (item.get() == nullptr) {
            continue;
        }
        u16 soldOut = s_Work.soldOut[i];
        u16 price = s_Work.prices[i];
        std::string unit = "Unit_Price" + std::to_string(static_cast<s32>(i));
        ui::Layer* layer = ui::g_Manager->findBind(unit.c_str());
        if (layer == nullptr) {
            // TODO (0x7100678040-0x7100678500): binds a new layer "Unit_Price" to the scene
            // "fldScene3d" under "root" and gives it the hook $_0, which keeps the unit over the
            // item while the item is shown:
            std::function<void()> follow = [item]() {
                // 0x7100679a18
                // TODO: places the unit at the item's position, hidden while the item is.
            };
            continue;
        }
        if ((~soldOut & 1) != 0) {
            layer->playAnim("Unit_Price_In", 0, false, false, false);
            SetPriceText(layer, price);
        }
    }
}

// Writes `price` with the message "Shop_00" into the "Txt_Price" pane of `layer`.
// 0x7100679500
void SetPriceText(ui::Layer* layer, s32 price) {
    msg::pm2::InsertValues values;
    values.values[0] = price;
    char16_t buf[0x80];
    size_t length = msg::pm2::ExpandText(values, buf, 0x80, "Shop_00");
    ui::UI* ui = layer->findUI(layer->m_Model, "Txt_Price");
    msg::TextWriter writer(*ui->m_TextPane.get()->m_Writer);
    writer.StartPrint();
    writer.resetCursor();
    msg::SetTextStyle(&writer, "Shop_00");
    nn::font::TextWriterBase<u16> printer(writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(buf), static_cast<s32>(length), 0, nullptr, nullptr);
    writer.SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer.EndPrint();
}

}  // namespace

// The shop's process while its layout is open: the balloons over the goods Mario stands at,
// the badge box ("Mobj_BoxBadgeA", badgeshop::badge_box_evt) and the purchase
// (badgeshop::buy_evt, "shop_buy").
// 0x7100678670
static void ShopMain() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr || mario->m_Flags == nullptr) {
        return;
    }

    s32 prevCursor = s_Work.selected;
    s32 found = -1;
    if (mario->isOnGround()) {
        math::Vec3 pos = mario->m_Position;
        for (s32 i = -1; i < s_Work.goodsCount; i++) {
            std::string boxName = (i < 0) ? "BB_BadgeBox" : ("BB_badgeshp" + std::to_string(i));
            if (wld::fld::g_Manager->m_ColManager->isContainBoundingBox(boxName, pos, 0.0f)) {
                found = (i == -1) ? -2 : i;
                break;
            }
        }
    }

    wld::fld::player::PlayerParam* param = wld::fld::g_Manager->m_PlayerManager->m_Param;
    bool noAccess = false;
    if (!param->canAccess(0)) {
        if (param->m_YAccessPosSet || (mario->m_StopWait->stopped && !mario->m_StopWait->restarting)) {
            noAccess = true;
        }
        if (param->m_YAccessPosSet || (mario->m_StopWait->stopped && !mario->m_StopWait->restarting)) {
            found = -1;
        }
    }

    s32 nextCursor = param->m_BalloonAccess ? -1 : found;
    if (nextCursor != -1 && (mario->m_StopWait->stopped && !mario->m_StopWait->restarting)) {
        noAccess = true;
    }

    if (s_Work.flags & 2) {
        as::Context* ctx = s_Work.mainEvt.get();
        if (ctx != nullptr && ctx->m_State == 1) {
            goto update_balloon;
        }
        s_Work.flags &= ~2u;
        if (s_Work.buyItem != "ITEM_NULL") {
            s_Work.soldOut[s_Work.cursor] |= 1;
            std::string gswf = "GSWF_EVT_BADGESHOP_SOLDOUT_" + std::to_string(s_Work.cursor);
            pouch::g_Switch->setGswf(gswf.c_str(), true);
        }
        mario->m_StopWait->restart(mario, "Shop", false);
    } else {
        u32 trig = pouch::g_PouchData->buttonTrigger;
        if (!noAccess && nextCursor >= 0 && nextCursor < s_Work.goodsCount && !(s_Work.soldOut[nextCursor] & 1)) {
            s_Work.selected = nextCursor;
            s_Work.cursor = nextCursor;
            if (trig & 0x100u) {
                mario->m_StopWait->requestStop(mario, "Shop", as::ContextHandle(), true, false, 0, false, false, false, false);
                as::ScriptHandle script = as::g_Manager->findScript("evt_badgeshop");
                s_Work.mainEvt = as::g_Manager->createNamedContext("shop_buy", script, "void badgeshop::buy_evt()", 0, 0x8000, 2);
                s_Work.flags |= 2u;
                s_Work.selected = nextCursor;
                s_Work.buyItem = "ITEM_NULL";
            }
        } else if (!noAccess && nextCursor == -2) {
            s_Work.selected = -2;
            if (trig & 0x100u) {
                mario->m_StopWait->requestStop(mario, "Shop", as::ContextHandle(), true, false, 0, false, false, false, false);
                as::ScriptHandle script = as::g_Manager->findScript("evt_badgeshop");
                s_Work.mainEvt = as::g_Manager->createNamedContext("shop_buy", script, "void badgeshop::badge_box_evt()", 0, 0x8000, 2);
                s_Work.flags |= 2u;
                s_Work.selected = -2;
                s_Work.buyItem = "ITEM_NULL";
            }
        } else {
            s_Work.selected = -1;
        }
    }

update_balloon:
    s32 cur = s_Work.selected;
    if (prevCursor != cur) {
        if (cur >= 0) {
            char name[0x20];
            std::sprintf(name, "bdg%d", cur);
            wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
            math::Vec3 pos = math::Vec3::Zero();
            if (wld::fld::item::Item* p = item.get()) {
                pos = p->m_Position;
            }
            pos.set_y(pos.get_y() + 3.6f);
            ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
            balloon->open("Balloon_A", "ActionBalloon_buy", nullptr, nullptr);
            balloon->m_Pos1 = pos;
            balloon->m_Flag90 = true;
            snd::se::Play("", "SE_SYS_Shop_Info_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        } else if (cur == -2) {
            wld::fld::mobj::MobjHandle box = wld::fld::mobj::GetHandle("Mobj_BoxBadgeA", wld::fld::mobj::MobjHandle());
            math::Vec3 pos = math::Vec3::Zero();
            if (wld::fld::mobj::Mobj* p = box.get()) {
                pos = p->m_Position;
            }
            pos.set_y(pos.get_y() + 3.6f);
            ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
            balloon->open("Balloon_A", "ActionBalloon_access", nullptr, nullptr);
            balloon->m_Pos1 = pos;
            balloon->m_Flag90 = true;
            snd::se::Play("", "SE_SYS_Shop_Info_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        } else {
            if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
                layer->playAnim("Shop_Normal_Name_Out", 0, false, false, false);
                if (!(s_Work.flags & 2)) {
                    layer->queueAnim("Shop_Normal_Name_Hide", 0);
                }
            }
            if (!(s_Work.flags & 2)) {
                snd::se::Play("", "SE_SYS_Shop_Info_Out", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
                ui::g_Manager->m_Explain->out(0);
            }
            goto update_items;
        }

        if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
            layer->playAnim("Shop_Normal_Name_In", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Shop_Info_In", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
        }
        ui::g_Manager->m_Explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    }

update_items:
    if (cur == -1 || noAccess) {
        ui::g_Manager->m_Explain->out(0);
    }
    for (s32 i = 0; i < s_Work.goodsCount; i++) {
        if (s_Work.soldOut[i] & 1) {
            char name[0x20];
            std::sprintf(name, "bdg%d", i);
            wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
            if (wld::fld::item::Item* p = item.get()) {
                p->hide();
            }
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
