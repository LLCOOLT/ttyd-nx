// The script namespace `shop`: the shops (shop::g_ShopWork) and their script types.

#include <string>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "shop/constants.h"
#include "fake.h"
#include "gfx/scene_obj.h"
#include "shop/shop.h"
#include "ui/hud/win_root.h"
#include "version.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/manager.h"
#include "wld/gfx_obj.h"
#include "gfx/camera.h"
#include "gfx/manager.h"
#include "gfx/srt.h"
#include "math/matrix.h"
#include "wld/res/res_script.h"
#include "ui/layer.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/model.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "ui/manager.h"
#include "ui/hud/balloon.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "gfx/shapes/text_pane.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/switch.h"
#include "snd/fnd/string_find.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/item/data.h"
#include <algorithm>
#include <cstring>
#include <functional>
#include <string>

#define HIDDEN __attribute__((visibility("hidden")))

using shop::GoodsInfo;
using shop::ObjInfo;
using shop::ShopperInfo;
using shop::TradeGoodsInfo;

/** The data of the item called `id` (through the item table's index). */
static inline const wld::fld::item::ItemData* FindItemData(const char* id) {
    u32 hash = snd::fnd::CalcCrc32(id, 0);
    return (*wld::fld::data::g_ItemFind.Search(wld::fld::data::g_ItemFind.m_Sorted,
                                               wld::fld::data::g_ItemFind.m_Count, hash, id, 0))
        ->m_Data;
}

namespace ui {
namespace hud {
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) bool g_CounterReady;
}  // namespace hud
}  // namespace ui

/** The windows' handlers (defined with the natives below). */
static void NameWinDisp(ui::hud::CounterEntry* win);
static void ListWinMain(ui::hud::CounterEntry* win);
static void ListWinDisp(ui::hud::CounterEntry* win);
static void PointWinDisp(ui::hud::CounterEntry* win);

namespace shop {

/** Shows or hides the price of the goods (the layers Unit_Price0 to Unit_Price9). */
void DispUnitPrice(bool show) {
    for (s32 i = 0; i < 10; i++) {
        std::string name = std::move(std::to_string(i).insert(0, "Unit_Price"));
        ui::Layer* layer = ui::g_Manager->findBind(name.c_str());
        // A layer without parts is left alone.
        if (layer != nullptr && !layer->m_Parts.empty()) {
            if (show) {
                layer->show();
            } else {
                layer->hide();
            }
        }
    }
}

/**
 * Update the shop's three info panels: the goods and its stock (Lct_Info_Shop_01), the items carried
 * (Lct_Info_Shop_02) and the deposit (Lct_Info_Shop_03).
 */
void UpdateShopInfo1();
void UpdateShopInfo2();
HIDDEN void UpdateShopInfo3();

}  // namespace shop

namespace shop {

ShopWork g_ShopWork;
char g_ShopMapName[0x10];

ShopPointItem g_ShopPointItems[SHOP_POINT_ITEM_MAX] = {
    {10, "ITEM_USE_KINOKO"},
    {20, "ITEM_USE_KOORINO_IBUKI"},
    {30, "ITEM_USE_SUPER_KINOKO"},
    {50, "ITEM_USE_KAMINARI_DOKKAN"},
    {70, "ITEM_USE_KIRAKIRA_OTOSHI"},
    {100, "ITEM_USE_GOLD_INGOT"},
    {150, "ITEM_USE_KINKYUU_KINOKO"},
    {200, "ITEM_USE_ULTRA_KINOKO"},
    {250, "ITEM_USE_ROYAL_JELLY"},
    {300, "ITEM_USE_GOLD_INGOT3"},
    {-1, ""},
};

}  // namespace shop

namespace shop {

/**
 * The items-carried panel (Lct_Info_Shop_02): the items carried and the room for more (20 slots with the key
 * item ITEM_KEY_POUCH, 15 without).
 */
void UpdateShopInfo2() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 have = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            have++;
        }
    }
    pouch = pouch::g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? 20 : 15;
    s32 free = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 max = have + free;
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr && !layer->m_Parts.empty()) {
        msg::TextWriter writer(*layer->findUI("Lct_Info_Shop_02", "Txt_Title")->m_TextPane.get()->m_Writer.get());
        writer.StartPrint();
        writer.resetCursor();
        msg::PrintLabel(&writer, "Shop_Info_01");
        writer.EndPrint();
        layer->setPartText("Lct_Info_Shop_02", "Txt_Num_Top", "Shop_Info_Num_Top", have, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_02", "Txt_Num_Top_Sdw", "Shop_Info_Num_Top", have, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_02", "Txt_Num_Bottom", "Shop_Info_Num_Bottom", max, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_02", "Txt_Num_Bottom_Sdw", "Shop_Info_Num_Bottom", max, 0, 0, 0);
        layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_Type_Item", 1, false, false, false);
    }
}

/**
 * The deposit panel (Lct_Info_Shop_03): the items kept at the shop and the room for them (the 32 keep
 * slots).
 */
void UpdateShopInfo3() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 kept = 0;
    for (s32 i = 0; i < pouch::KEEP_ITEM_COUNT; i++) {
        if (pouch->keepItems[i] != pouch::ITEM_NULL) {
            kept++;
        }
    }
    pouch = pouch::g_PouchData;
    s32 free = 0;
    for (s32 i = 0; i < pouch::KEEP_ITEM_COUNT; i++) {
        if (pouch->keepItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 max = kept + free;
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr && !layer->m_Parts.empty()) {
        msg::TextWriter writer(*layer->findUI("Lct_Info_Shop_03", "Txt_Title")->m_TextPane.get()->m_Writer.get());
        writer.StartPrint();
        writer.resetCursor();
        msg::PrintLabel(&writer, "Shop_Info_03");
        writer.EndPrint();
        layer->setPartText("Lct_Info_Shop_03", "Txt_Num_Top", "Shop_Info_Num_Top", kept, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_03", "Txt_Num_Top_Sdw", "Shop_Info_Num_Top", kept, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_03", "Txt_Num_Bottom", "Shop_Info_Num_Bottom", max, 0, 0, 0);
        layer->setPartText("Lct_Info_Shop_03", "Txt_Num_Bottom_Sdw", "Shop_Info_Num_Bottom", max, 0, 0, 0);
        layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Type_Deposit", 1, false, false, false);
    }
}

/**
 * The goods panel (Lct_Info_Shop_01): the shop points ("Info_Shop_Type_Point") and whether the goods the
 * cursor is on is in stock ("Info_Shop_Stock_Present" or "_None").
 */
void UpdateShopInfo1() {
    s16 point = pouch::g_PouchData->shopPoint;
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr && !layer->m_Parts.empty()) {
        layer->setText(std::string("Lct_Info_Shop_01/Txt_Title"), std::string("Shop_Info_00"));
        layer->setText(std::string("Lct_Info_Shop_01/Txt_Num"), std::string("Shop_Info_Num0"), point);
        layer->setText(std::string("Lct_Info_Shop_01/Txt_Num_Sdw"), std::string("Shop_Info_Num0"), point);
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Point", 1, false, false, false);
        std::string id;
        std::string name;
        s32 i = 0;
        shop::ShopPointItem* item;
        for (item = shop::g_ShopPointItems; item->m_Point != -1; item++, i++) {
            pouch::PouchData* pouch = pouch::g_PouchData;
            if (item->m_Point <= pouch->shopPoint && ((pouch->shopPointExchanged >> i) & 1) == 0) {
                break;
            }
        }
        if (item->m_Point != -1) {
            const as::basic_string& itemId = item->m_ItemId;
            id.assign(itemId.data(), itemId.size());
            name.assign(FindItemData(item->m_ItemId.c_str())->labelName);
            layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Stock_Present", 2, false, false, false);
            return;
        }
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Stock_None", 2, false, false, false);
    }
}

}  // namespace shop

/** Opens a window of `desc` in the first free counter entry: its index. */
static s32 OpenWindow(const ui::hud::CounterDesc* desc) {
    // FAKE: the flag is read as a byte and compared with 1, as in OpenCounter.
    ui::hud::CounterEntry* entry = ui::hud::g_CounterEntries;
    s32 count = *reinterpret_cast<const u8*>(&ui::hud::g_CounterReady) == 1 ? ui::hud::COUNTER_ENTRY_COUNT : 0;
    s32 index = 0;
    // Kept (possibly original): loop pragma: the game keeps this search a loop unrolled twice; clang would
    // unroll it fully and then keep the caller's loop over the windows rolled.
#pragma clang loop unroll_count(2)
    for (; index < count; index++, entry++) {
        if (!(entry->flags & ui::hud::COUNTER_ENTRY_ACTIVE)) {
            break;
        }
    }
    // BUG: when no entry is free, the one after the last is written.
    entry->flags = ui::hud::COUNTER_ENTRY_ACTIVE;
    entry->state = ui::hud::COUNTER_STATE_IDLE;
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

namespace {

/**
 * The first row of the shop `shop` in data_ui.elf's shop table through `items`, and the number of its rows;
 * null and 0 without the table (as src/script/muj_10.cpp's).
 */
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
    while (first->shop == nullptr || std::strcmp(first->shop, shop) != 0) {
        first++;
    }
    s32 n = 0;
    while (first[n].shop == nullptr ||
           (std::strcmp(first[n].shop, "END") != 0 && std::strcmp(first[n].shop, first->shop) == 0)) {
        n++;
    }
    *items = first;
    return n;
}

/** The map object `name` of `manager`, or null. */
inline wld::fld::mobj::Mobj* FindMobj(wld::fld::mobj::Manager* manager, const char* name) {
    for (auto it = manager->m_ChrList.begin(); it != manager->m_ChrList.end(); ++it) {
        if (std::strcmp(it->m_Name, name) == 0) {
            return wld::chr::DynamicCast<wld::fld::mobj::Mobj>(&*it);
        }
    }
    return nullptr;
}

/** The render object the model of `chr` shows now, or null. */
inline gfx::models::DefaultObj* ShownObj(wld::chr::Chr* chr) {
    return chr->m_ModelLoads.m_Model->getCurrentObj();
}

/** Gives `npc` the talk event `name` of `script`. */
inline void SetTalkEvent(wld::fld::npc::Npc* npc, const char* name, as::ScriptHandle script) {
    npc->setTalkEvent(name, script);
}

/** A function-local copy of the identity matrix, set up on first use. */
inline const math::Mtx43& IdentityMatrix() {
    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return s_Identity;
}

/** Whether a renderer entry is called `name`. */
struct IsNamed {
    const char* name;
    bool operator()(const gfx::Renderer::Entry& entry) const { return std::strcmp(entry.m_Name, name) == 0; }
};

}  // namespace

/**
 * Sets up the shop: its map objects `objList`, the goods (the list "goodsList" of the shop's data), the
 * shopkeeper, the trade goods and the house's map object; Mri07Setup's (`mri07`) has its own goods lists.
 */
void Setup_core(CScriptArray* objList, const as::string& goodsList, shop::ShopperInfo* shopper,
                const as::string& tradeList, const as::string& houseMobjId, bool mri07) {
    shop::ShopWork& work = shop::g_ShopWork;
    work.m_Closing = false;
    work.m_Mri07 = mri07;
    std::strncpy(shop::g_ShopMapName, pouch::g_PouchData->mapName.c_str(), sizeof(shop::g_ShopMapName) - 1);
    work.m_Flags = 0;

    work.m_Objs.resize(objList->GetSize());
    for (u32 i = 0; i < objList->GetSize(); i++) {
        work.m_Objs[i] = *static_cast<shop::ObjInfo**>(objList->At(i));
    }

    {
        const wld::fld::data::UIShopData* rows;
        u32 count = FindShopCount(goodsList.c_str(), &rows);
        work.m_Goods.resize(count);
        for (u32 i = 0; i < count; i++) {
            work.m_Goods[i].m_ItemNo = rows[i].item;
            work.m_Goods[i].m_SellPrice = rows[i].price;
            work.m_Goods[i].m_SoldOut = rows[i].soldOut;
            work.m_Goods[i].m_ObjIndex = -1;
        }
    }
    work.m_Shopper = shopper;
    {
        const wld::fld::data::UIShopData* rows;
        u32 count = FindShopCount(tradeList.c_str(), &rows);
        work.m_TradeGoods.resize(count);
        for (u32 i = 0; i < count; i++) {
            work.m_TradeGoods[i].m_ItemNo = rows[i].item;
            work.m_TradeGoods[i].m_TradePrice = rows[i].price;
        }
    }

    work.m_GoodsCount = 6;
    const char* mapName = pouch::g_PouchData->mapName.c_str();
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    work.m_ShopperNpc = nullptr;
    for (s32 i = 0; i < work.m_GoodsCount; i++) {
        math::Mtx43 mtx = IdentityMatrix();
        gfx::models::DefaultObj* obj = nullptr;
        if (houseMobjId.empty()) {
            obj = ShownObj(gmap);
        } else {
            wld::fld::mobj::Mobj* mobj = FindMobj(wld::fld::g_Manager->m_MobjManager, houseMobjId.c_str());
            if (mobj != nullptr) {
                work.m_ShopperNpc = reinterpret_cast<wld::fld::npc::Npc*>(mobj);
                obj = ShownObj(mobj);
            }
        }
        if (obj != nullptr) {
            s32 bone = obj->m_Locators->findBoneIndex(work.m_Objs[i]->m_MapObj.c_str());
            if (bone >= 0) {
                work.m_Goods[i].m_ObjIndex = bone;
                mtx = math::Mtx43(obj->m_Locators->m_Skeleton->GetWorldMtxArray()[bone]._m);
            }
        }

        char name[0x20];
        std::sprintf(name, "shp%d", i);
        wld::fld::item::SetupParam param;
        // The first field of SetupParam holds the map; it has no name yet.
        std::memcpy(param.pad_0, &gmap, sizeof(gmap));
        param.fromType = wld::fld::item::FROM_TYPE_STAY;
        param.name = name;
        param.itemId = work.m_Goods[i].m_ItemNo.c_str();
        param.pos = math::Vec3(mtx._m.val[3]);
        param.noTypeSetup = true;
        wld::fld::item::Item* item = wld::fld::g_Manager->m_ItemManager->entry(&param).get();
        // FAKE: no code; keeps the tests for a missing item, which the first store through it would make
        // unneeded.
        FAKE_BARRIER();
        item->m_GetEventType = wld::fld::item::GET_EVENT_SHOP;
        item->m_StateManager->change(wld::fld::item::ITEM_STATE_WAIT);
        item->m_StatusFlags &= ~wld::chr::STATUS_NO_TOUCH;
        item->m_ItemFlags |= wld::fld::item::ITEM_FLG_NO_GET;
        item->setCheckToHitMap(false);

        // The goods' access box: those beside the shopkeeper have a narrower one, moved aside.
        math::Vec3 size(2.5f, 3.0f, 1.25f);
        math::Vec3 offset(0.0f, 0.0f, 3.0f);
        if ((std::strcmp(mapName, "nok_00") == 0 || std::strcmp(mapName, "tik_00") == 0 ||
             std::strcmp(mapName, "tou_01") == 0) &&
            i == 5) {
            offset = math::Vec3(-0.25f, 0.0f, 3.0f);
            size = math::Vec3(2.25f, 3.0f, 1.25f);
        } else if (std::strcmp(mapName, "bom_02") == 0 && i == 0) {
            offset = math::Vec3(0.25f, 0.0f, 3.0f);
            size = math::Vec3(2.25f, 3.0f, 1.25f);
        }
        math::Vec3 center = mtx.Transform(offset);
        std::sprintf(name, "BB_shp%d", i);
        wld::fld::g_Manager->m_ColManager->addBoundingBox(name, center, size, mtx, "", "");

        u16& flags = work.m_GoodsFlags[i];
        flags = 0;
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_CONTACT_LENS") {
            if (pouch::g_PouchData->checkItem("ITEM_KEY_CONTACT_LENS") != 0 || work.m_Goods[i].m_SoldOut) {
                flags |= shop::GOODS_FLAG_GONE;
                if (work.m_Goods[i].m_SoldOut) {
                    flags |= shop::GOODS_FLAG_SOLD_OUT;
                }
            }
        }
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_LUIGI__BOOK1" &&
            pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK1") != 0) {
            flags |= shop::GOODS_FLAG_GONE;
        }
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_LUIGI__BOOK2" &&
            pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK2") != 0) {
            flags |= shop::GOODS_FLAG_GONE;
        }
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_LUIGI__BOOK3" &&
            pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK3") != 0) {
            flags |= shop::GOODS_FLAG_GONE;
        }
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_LUIGI__BOOK4" &&
            pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK4") != 0) {
            flags |= shop::GOODS_FLAG_GONE;
        }
        if (work.m_Goods[i].m_ItemNo == "ITEM_KEY_LUIGI__BOOK5" &&
            pouch::g_PouchData->checkItem("ITEM_KEY_LUIGI__BOOK5") != 0) {
            flags |= shop::GOODS_FLAG_GONE;
        }
    }

    if (wld::fld::npc::Npc* npc =
            wld::fld::npc::GetHandle(work.m_Shopper->m_Name.c_str(), wld::fld::npc::NpcHandle()).get()) {
        const char* event =
            work.m_Mri07 ? "mri_07::custom_shop::shopper_talk_evt" : "shop::shopper_talk_evt";
        SetTalkEvent(npc, event, as::ScriptHandle(as::Context::current()->m_Script.get()));
    }

    work.m_MainEvt = as::g_Manager->createNamedContext(
        "shop_main", as::Context::current()->m_Script, "void shop::main_evt()",
        0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);

    /**
     * The shop's three windows: name, list and points. Not const: the game reads the rectangles from the
     * table at run time.
     */
    static ui::hud::CounterDesc s_WindowDescs[3] = {
        {2, 0, 8, {-150, 120, 300, 50}, 0xffffa42b, nullptr,
         NameWinDisp},
        {2, 0, 8, {-240, -130, 500, 80}, 0xfff0f0f0,
         ListWinMain,
         ListWinDisp},
        {2, 0, 8, {-250, -130, 150, 45}, 0xfff0f0f0, nullptr,
         PointWinDisp},
    };
    for (s32 w = 0; w < 3; w++) {
        work.m_Windows[w] = OpenWindow(&s_WindowDescs[w]);
    }

    work.m_StandingGoods = -1;
    work.m_PriceVisible = true;

    {
        wld::fld::cases::Check_Access::Param* access = new wld::fld::cases::Check_Access::Param(1);
        std::string caseName = "a_shop_keihin";
        wld::fld::cases::EntryData data;
        data.m_Type = collision::hit::HIT_PLACE_FRONT;
        data.m_Flags = wld::fld::cases::Obj::FLG_LOCK;
        data.m_Name = caseName.c_str();
        data.m_Locate = "map/a_shop_keihin";
        data.m_Func = work.m_Mri07 ? "mri_07::custom_shop::evt_shoplist" : "shop::evt_shoplist";
        // The shop has a check object of its own, as a bero door does (link_bero_door.cpp).
        static wld::fld::cases::Check_Access s_Check;
        data.m_Check = &s_Check;
        typedef wld::fld::cases::Check_Access::Param Param;
        typedef wld::fld::cases::any_unique::any_ptr<Param> ParamHolder;
        // The check's own parameters (no balloon) are put in first, then replaced by the shop's.
        Param* none = new Param(0);
        ParamHolder* holder = new ParamHolder(none);
        delete data.m_Param.m_Ptr;
        data.m_Param.m_Ptr = holder;
        ParamHolder* accessHolder = new ParamHolder(access);
        // FAKE: the assume tells what the first holder contains; without it the delete is a virtual call.
        __builtin_assume(holder->m_Ptr == none);
        holder->ParamHolder::~any_ptr();
        ::operator delete(holder);
        data.m_Param.m_Ptr = accessHolder;
        data.m_Script = wld::fld::g_Manager->m_GmapManager->getGmap()
                            ->m_ScriptRes.getAs<wld::res::ResScript>()
                            ->getScript();
        wld::fld::g_Manager->m_CasesManager->entry(data);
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
        if (layer->m_Model != nullptr) {
            float32x4_t pos = {0.0f, 0.0f, -210.0f, 0.0f};
            layer->m_Model->m_Translate = pos;
        }
        layer->hide();
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Token", "Info_Shop_Hide", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
        shop::UpdateShopInfo1();
        shop::UpdateShopInfo2();
        shop::UpdateShopInfo3();
    });

    objList->Release();
    shopper->Release();
    as::Context::current()->done();
}

/** An empty shopkeeper's record for the script. */
static ShopperInfo* CreateShopperInfo() {
    ShopperInfo* info = new ShopperInfo();
    info->AddRef();
    return info;
}

/** A shopkeeper's record with the name, the event functions and the messages. */
static ShopperInfo* CreateShopperInfo(as::string name, as::string fook_evt, as::string buy_evt, CScriptArray* msg_label) {
    ShopperInfo* info = new ShopperInfo();
    info->m_Name = name;
    info->m_FookEvt = fook_evt;
    info->m_BuyEvt = buy_evt;
    if (msg_label != nullptr) {
        info->m_MsgLabel = CScriptArray::Create(msg_label->GetArrayObjectType());
        info->m_MsgLabel->Resize(msg_label->GetSize());
        for (u32 i = 0; i < msg_label->GetSize(); i++) {
            as::string label = *static_cast<as::string*>(msg_label->At(i));
            *static_cast<as::string*>(info->m_MsgLabel->At(i)) = label;
        }
        msg_label->Release();
    } else {
        info->m_MsgLabel = nullptr;
    }
    info->AddRef();
    return info;
}

/** An empty record of a place for goods. */
static ObjInfo* CreateObjInfo() {
    ObjInfo* info = new ObjInfo();
    info->AddRef();
    return info;
}

/** The record of the place for goods at `mapobj`. */
static ObjInfo* CreateObjInfo(as::string mapobj) {
    ObjInfo* info = new ObjInfo();
    info->m_MapObj = mapobj;
    info->AddRef();
    return info;
}

/** An empty record of goods. */
static GoodsInfo* CreateGoodsInfo() {
    GoodsInfo* info = new GoodsInfo();
    info->AddRef();
    return info;
}

/** The record of goods: the item, its price and whether it is sold out. */
static GoodsInfo* CreateGoodsInfo(as::string item_no, s32 sell_price, bool sold_out) {
    GoodsInfo* info = new GoodsInfo();
    info->m_ItemNo = item_no;
    info->m_SellPrice = sell_price;
    info->m_SoldOut = sold_out;
    info->AddRef();
    return info;
}

/** An empty record of goods for shop points. */
static TradeGoodsInfo* CreateTradeGoodsInfo() {
    TradeGoodsInfo* info = new TradeGoodsInfo();
    info->AddRef();
    return info;
}

/** The record of goods for shop points: the item, its price and its price before a discount. */
static TradeGoodsInfo* CreateTradeGoodsInfo(as::string item_no, s32 trade_price, s32 original_trade_price) {
    TradeGoodsInfo* info = new TradeGoodsInfo();
    info->m_ItemNo = item_no;
    info->m_TradePrice = trade_price;
    info->m_OriginalTradePrice = original_trade_price;
    info->AddRef();
    return info;
}

/** Opens a shop. */
static void Setup(CScriptArray* obj_list, const as::string& goods_list, ShopperInfo* shopper,
                  const as::string& trade_list, const as::string& house_mobj_id) {
    Setup_core(obj_list, goods_list, shopper, trade_list, house_mobj_id, false);
}

/** Opens the shop in the Great Tree (mri_07). */
static void Mri07Setup(CScriptArray* obj_list, const as::string& goods_list, ShopperInfo* shopper,
                       const as::string& trade_list, const as::string& house_mobj_id) {
    Setup_core(obj_list, goods_list, shopper, trade_list, house_mobj_id, true);
}

/** Hides the shop's windows. */
static void DisplayOff() {
    shop::g_ShopWork.m_Flags &= ~shop::SHOP_FLAG_DISPLAY;
    as::Context::current()->done();
}

/** Shows the shop's selection message. */
static void DisplayOnSelectMsg() {
    shop::g_ShopWork.m_Flags |= shop::SHOP_FLAG_SELECT_MSG;
    as::Context::current()->done();
}

/** Hides the shop's selection message. */
static void DisplayOffSelectMsg() {
    shop::g_ShopWork.m_Flags &= ~shop::SHOP_FLAG_SELECT_MSG;
    as::Context::current()->done();
}

/** The name of the shopkeeper. */
static as::string GetShopperName() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_Name;
}

/** The name label, id and price of the goods the cursor is on. */
static void GetValue(as::string& namemsglabel, as::string& item_no, s32& sell_price) {
    namemsglabel = FindItemData(shop::g_ShopWork.m_Goods[shop::g_ShopWork.m_CurrentGoods].m_ItemNo.c_str())->labelName;
    item_no = shop::g_ShopWork.m_Goods[shop::g_ShopWork.m_CurrentGoods].m_ItemNo;
    sell_price = shop::g_ShopWork.m_Goods[shop::g_ShopWork.m_CurrentGoods].m_SellPrice;
    as::Context::current()->done();
}

/** The shopkeeper's message of kind `kind`. */
static as::string GetShopMessage(s32 kind) {
    as::Context::current()->done();
    return *static_cast<as::string*>(shop::g_ShopWork.m_Shopper->m_MsgLabel->At(kind));
}

/** Sets the item being bought. */
static void SetBuyItem(const as::string& item_id) {
    shop::g_ShopWork.m_BuyItem = item_id;
    as::Context::current()->done();
}

/** Sets the script function the shop calls first. */
static void SetFookEventFunc(const as::string& func) {
    shop::g_ShopWork.m_Shopper->m_FookEvt = func;
    as::Context::current()->done();
}

/** The script function the shop calls first. */
static as::string GetFookEventFunc() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_FookEvt;
}

/** The script function the shop calls for a purchase. */
static as::string GetBuyEventFunc() {
    as::Context::current()->done();
    return shop::g_ShopWork.m_Shopper->m_BuyEvt;
}

/** The shop points the reward `item_id` takes, or -1. */
static s32 FindShopPoint(as::string& item_id) {
    as::Context::current()->done();
    for (shop::ShopPointItem* item = shop::g_ShopPointItems; item->m_Point != -1; item++) {
        if (item->m_ItemId == item_id) {
            return item->m_Point;
        }
    }
    return -1;
}

/**
 * The first reward the shop points reach that is not taken yet: its id and name label; false (and both
 * empty) when there is none.
 */
static bool CheckShopPoint(as::string& item_id, as::string& item_name) {
    as::Context::current()->done();
    std::string id;
    std::string name;
    bool found = false;
    s32 i = 0;
    for (shop::ShopPointItem* item = shop::g_ShopPointItems; item->m_Point != -1; item++, i++) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        if (item->m_Point <= pouch->shopPoint && ((pouch->shopPointExchanged >> i) & 1) == 0) {
            const as::basic_string& itemId = item->m_ItemId;
            id.assign(itemId.data(), itemId.size());
            name.assign(FindItemData(item->m_ItemId.c_str())->labelName);
            found = true;
            break;
        }
    }
    item_id = id.c_str();
    item_name = name.c_str();
    return found;
}

/** The id and name label of the reward for `point` shop points (both empty when none). */
static void ShopPointItem(s32 point, as::string& item_id, as::string& item_name) {
    item_id = "ITEM_NONE";
    item_name = "";
    for (shop::ShopPointItem* item = shop::g_ShopPointItems; item->m_Point != -1; item++) {
        if (item->m_Point == point) {
            item_id = item->m_ItemId;
            item_name = FindItemData(item->m_ItemId.c_str())->labelName;
            break;
        }
    }
    as::Context::current()->done();
}

/** Gives the rewards the shop points have reached, once each. */
static void ExchangeShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 i = 0;
    for (shop::ShopPointItem* item = shop::g_ShopPointItems; item->m_Point != -1; item++, i++) {
        if (item->m_Point <= pouch->shopPoint && !(pouch->shopPointExchanged & (1u << i))) {
            pouch->shopPointExchanged |= 1u << i;
            break;
        }
    }
    as::Context::current()->done();
}

/** The shop points. */
static s32 GetShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    as::Context::current()->done();
    return pouch->shopPoint;
}

// The time limit of the time-service mails, in milliseconds: buying within it doubles the points.
static const s64 TIME_SERVICE_MSEC = 900000;

/**
 * Adds `point` shop points (at most SHOP_POINT_MAX), doubled in a shop whose time-service mail was read and
 * whose time (time_mri_07, time_usu_01, time_rsh_03) is under the limit.
 */
static void AddShopPoint(s32 point, s64 time_mri_07, s64 time_usu_01, s64 time_rsh_03) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "mri_07") == 0) {
        bool service = pouch::g_Switch->getGswf("GSWF_EVT_MAIL_TIMESERVICE_MRI_07");
        point <<= (service && time_mri_07 < TIME_SERVICE_MSEC);
    }
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "usu_01") == 0) {
        bool service = pouch::g_Switch->getGswf("GSWF_EVT_MAIL_TIMESERVICE_USU_01");
        point <<= (service && time_usu_01 < TIME_SERVICE_MSEC);
    }
    if (std::strncmp(pouch::g_PouchData->mapName.c_str(), "rsh_03", 6) == 0) {
        bool service = pouch::g_Switch->getGswf("GSWF_EVT_MAIL_TIMESERVICE_RSH_03");
        point <<= (service && time_rsh_03 < TIME_SERVICE_MSEC);
    }
    s16 total = pouch->shopPoint + static_cast<s16>(point);
    if (total >= 300) {
        total = 300;
    }
    pouch->shopPoint = total;
    as::Context::current()->done();
}

/** Sets the shop points to 0 and opens their rewards again. */
static void ResetShopPoint() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    pouch->shopPoint = 0;
    pouch->shopPointExchanged = 0;
    as::Context::current()->done();
}

/**
 * Gives the item table the trade prices of the shop's trade goods, keeping the table's own in
 * m_OriginalTradePrice for RestoreDatabase.
 */
static void ArrangeDatabase() {
    std::vector<shop::TradeGoodsInfo>& goods = shop::g_ShopWork.m_TradeGoods;
    shop::TradeGoodsInfo* trade = goods.data();
    shop::TradeGoodsInfo* end = trade + goods.size();
    for (; trade != end; trade++) {
        if (static_cast<const as::basic_string&>(trade->m_ItemNo).empty()) {
            continue;
        }
        trade->m_OriginalTradePrice = FindItemData(trade->m_ItemNo.c_str())->tradePrice;
        const_cast<wld::fld::item::ItemData*>(FindItemData(trade->m_ItemNo.c_str()))->tradePrice = trade->m_TradePrice;
    }
    as::Context::current()->done();
}

/** Puts the item table's own trade prices back. */
static void RestoreDatabase() {
    std::vector<shop::TradeGoodsInfo>& goods = shop::g_ShopWork.m_TradeGoods;
    shop::TradeGoodsInfo* trade = goods.data();
    shop::TradeGoodsInfo* end = trade + goods.size();
    for (; trade != end; trade++) {
        if (static_cast<const as::basic_string&>(trade->m_ItemNo).empty()) {
            continue;
        }
        s32 price = trade->m_OriginalTradePrice;
        const_cast<wld::fld::item::ItemData*>(FindItemData(trade->m_ItemNo.c_str()))->tradePrice = price;
    }
    as::Context::current()->done();
}

/** The name label, prices and BP of the item `item_id`. */
static void GetNamePrice(const as::string& item_id, as::string& namemsglabel, s32& sell_price, s32& trade_price,
                         s32& need_bp) {
    namemsglabel = FindItemData(item_id.c_str())->labelName;
    sell_price = FindItemData(item_id.c_str())->price;
    trade_price = FindItemData(item_id.c_str())->tradePrice;
    need_bp = FindItemData(item_id.c_str())->needBp;
    as::Context::current()->done();
}

/** The name label, star piece price and BP of the item `item_id`. */
static void GetNamePricestarBp(const as::string& item_id, as::string& namemsglabel, s32& trade_price,
                               s32& batch_point) {
    namemsglabel = FindItemData(item_id.c_str())->labelName;
    trade_price = FindItemData(item_id.c_str())->starPiecePrice;
    batch_point = FindItemData(item_id.c_str())->needBp;
    as::Context::current()->done();
}

// What Close keeps in m_NativeWork: the step it is at.
static const s32 CLOSE_START = 0;
static const s32 CLOSE_WAIT = 1;

/**
 * Closes the shop: when its goods "shp0" is there, marks the shop closing and waits 30 frames of the field
 * clock (the frames left kept in m_NativeWork2).
 */
static void Close() {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    f32& timer = as::Context::current()->m_NativeWork2.refFloat();
    if (as::Context::running()->isFirstCall()) {
        if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() == nullptr) {
            as::Context::current()->done();
            return;
        }
        step = CLOSE_START;
        timer = 30.0f;
    }
    switch (step) {
    case CLOSE_START:
        shop::g_ShopWork.m_Closing = true;
        step = CLOSE_WAIT;
        break;
    case CLOSE_WAIT:
        timer -= pouch::g_PouchData->fieldTimeStep;
        if (!(timer > 0.0f)) {
            as::Context::current()->done();
            return;
        }
        break;
    }
    as::Context::running()->wait();
}

namespace shop {

static void SetPriceText(ui::Layer* layer, s32 price);

/** The item `handle` names, or null. */
// FAKE: the index is tested here and the slot by the out-of-line GetHandleObject, inlined only at the link,
// so that a missing index keeps a way of its own.
static inline wld::fld::item::Item* FindItem(const wld::fld::item::ItemHandle& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    return static_cast<wld::fld::item::Item*>(util::GetHandleObject(handle));
}

/**
 * Shows the price unit "Unit_Price<i>" over each goods, bound to its item "shp<i>": a unit not bound yet is
 * set up in the scene "fldScene3d" under "root" and shown once it is built.
 */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) static void name_disp_all() {
    for (s32 i = 0; i < g_ShopWork.m_GoodsCount; i++) {
        u8 show = g_ShopWork.m_PriceVisible;
        if (g_ShopWork.m_GoodsFlags[i] & GOODS_FLAG_GONE) {
            show = false;
        }
        char priceText[0x40];
        char name[0x20];
        std::sprintf(name, "shp%d", i);
        wld::fld::item::Item* item = FindItem(wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle()));
        math::Vec3 pos;
        if (item != nullptr) {
            pos = item->m_Position;
        }
        gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
        math::Mtx43 view = camera->m_ViewMtx;
        math::Mtx44 proj = camera->m_ProjMtx;
        const GoodsInfo& goods = g_ShopWork.m_Goods[i];
        math::Vec3 screen = proj.TransformCoord(view.Transform(math::Vec3(pos.get_x(), pos.get_y() + 2.0f, pos.get_z())));
        screen = math::Vec3(screen.get_x() * 960.0f, screen.get_y() * 540.0f, -210.0f);
        std::sprintf(priceText, "%d", goods.m_SellPrice);
        math::Mtx43 world = math::Mtx43::Identity();
        s32 price = g_ShopWork.m_Goods[i].m_SellPrice;
        std::string unit = std::move(std::to_string(i).insert(0, "Unit_Price"));
        ui::Layer* layer = ui::g_Manager->findBind(unit.c_str());
        if (layer != nullptr) {
            if (!layer->m_Parts.empty()) {
                if (show) {
                    layer->show();
                } else {
                    layer->hideOutOfLine();
                }
                if (item != nullptr && layer->m_Model != nullptr) {
                    layer->m_Model->m_Translate = (item->m_Position + math::Vec3(0.0f, 2.0f, 0.0f))._v;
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
        gfx::SceneObj* scene = dynamic_cast<gfx::SceneObj*>(gfx::g_Manager->m_Renderer->findObj("fldScene3d"));
        layer->setup("Unit_Price", root, scene);
        // Draws the unit in the field's layer pass, turned to the camera, over its item.
        std::function<void()> onLoaded = [layer, screen, price, item, i, show]() {
            for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
                part->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
            }
            for (const std::unique_ptr<ui::BindModel>& part : layer->m_Parts) {
                part->m_Obj->m_RenderPass = gfx::models::DefaultObj::RENDER_PASS_LDR;
            }
            if (show) {
                layer->show();
            } else {
                layer->hideOutOfLine();
            }
            if (ui::BindModel* model = layer->m_Model) {
                model->m_Obj->m_Srt->setBillboardType(1);
                model->m_Obj->m_Srt->setBillboard(::g_Wld->m_GfxObj->getCamera3d());
            }
            math::Vec3 itemPos;
            if (item != nullptr) {
                itemPos = item->m_Position;
            }
            ui::Layer* l = layer;
            ui::BindModel* m = l->m_Model;
            // FAKE: no code; the missing layer is hidden, so that the test for it is not dropped because of
            // the write through it.
            FAKE_VALUE_VOLATILE(l);
            if (m != nullptr) {
                m->m_Translate = itemPos._v;
                l = layer;
            }
            float32x4_t scale = {0.0225f, 0.0225f, 0.0225f, 0.0f};
            l->m_Model->m_Scale = scale;
            layer->playAnim("Unit_Price_In", 0, false, false, false);
            SetPriceText(layer, price);
        };
        layer->setOnLoaded(onLoaded);
    }
}

}  // namespace shop

static void SetupShopPointWindow(ui::Layer* layer);

// Opens (on the first call) and then holds the shop point window "Wdw_ShopPoint" until the
// decide button, then closes it.
#if TTYD_VERSION >= 101
/** Whether a channel's animation has ended, true when there is none. */
static inline bool IsAnimEnd(const gfx::ModelAnim* anim) {
    return anim == nullptr || anim->isEnd();
}
#endif

/** Shows the shop point window and waits until it closes. */
static void ShopList() {
    if (as::Context::running()->isFirstCall()) {
        ui::Layer* layer = ui::g_Manager->findBind("Wdw_ShopPoint");
        if (layer == nullptr) {
            // A new layer under the node "root" of the scene "fldScene2d", set up once it is built.
            layer = ui::g_Manager->addBind("Wdw_ShopPoint");
            ui::SceneNode* root = ui::g_SceneNodes->m_First;
            while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
                root = root->m_Next;
            }
            gfx::SceneObj* scene = dynamic_cast<gfx::SceneObj*>(gfx::g_Manager->m_Renderer->findObj("fldScene2d"));
            layer->setup("Wdw_ShopPoint", root, scene);
            std::function<void()> onBuilt = [layer]() {
                SetupShopPointWindow(layer);
            };
            layer->setOnLoaded(onBuilt);
        } else {
            SetupShopPointWindow(layer);
        }
        {
            as::Context* context = as::Context::current();
            // The context's exit function closes the window if the script is stopped.
            std::function<void()> onExit = []() {
                ui::Layer* window = ui::g_Manager->findBind("Wdw_ShopPoint");
                window->playAnim("Wdw_ShopPoint_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Window_ShopGift_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            };
            context->m_AbortHandler = onExit;
        }
        snd::se::Play("", "SE_SYS_Window_ShopGift_Open", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    // The window stays until the cancel button (bit 9 of the buttons pressed).
#if TTYD_VERSION >= 101
    // 1.0.1 also waits until the window is built and its opening animation has ended.
    ui::Layer* window;
    if ((pouch::g_PouchData->buttonTrigger & ui::hud::WIN_KEY_B) == 0 ||
        !(window = ui::g_Manager->findBind("Wdw_ShopPoint"))->isLoaded() || window->m_Parts.empty() ||
        !IsAnimEnd(window->m_Model->m_Obj->m_AnimSet->getAnime(0))) {
        as::Context::running()->wait();
        return;
    }
    window->playAnim("Wdw_ShopPoint_Out", 0, false, false, false);
#else
    if ((pouch::g_PouchData->buttonTrigger & ui::hud::WIN_KEY_B) == 0) {
        as::Context::running()->wait();
        return;
    }
    ui::g_Manager->findBind("Wdw_ShopPoint")->playAnim("Wdw_ShopPoint_Out", 0, false, false, false);
#endif
    snd::se::Play("", "SE_SYS_Window_ShopGift_Close", snd::Fade(0.0f), 0.0f, 1.0f);
    as::Context::current()->done();
}

/**
 * The goods' price units: each goods "shp%d" shown on its map object's locator (the process "ItemLctMain").
 */
static void ItemLctMain() {
    for (s32 i = 0; i < shop::g_ShopWork.m_GoodsCount; i++) {
        char name[0x20];
        std::sprintf(name, "shp%d", i);
        wld::fld::item::Item* item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle()).get();
        if (item == nullptr || !item->isVisible()) {
            continue;
        }
        // The models are reached without the handles' empty tests (operator->).
        gfx::models::DefaultObj* obj;
        if (shop::g_ShopWork.m_ShopperNpc != nullptr) {
            obj = reinterpret_cast<wld::chr::Chr*>(shop::g_ShopWork.m_ShopperNpc)->m_ModelLoads.m_Model->getCurrentObj();
        } else {
            obj = wld::fld::g_Manager->m_GmapManager->getGmap()->m_ModelLoads.m_Model->getCurrentObj();
        }
        if (obj == nullptr) {
            continue;
        }
        s32 objIndex = shop::g_ShopWork.m_Goods[i].m_ObjIndex;
        if (objIndex < 0) {
            continue;
        }
        item->m_Position = math::Vec3(obj->m_Locators->m_Skeleton->GetWorldMtxArray()[objIndex]._m.val[3]);
        item->updateRide();
    }
}

/** Opens one of the HUD's counter windows, if it is in use (as src/ui/hud/win_item.cpp). */
static inline void OpenCounterEntry(s32 index) {
    ui::hud::CounterEntry& entry = ui::hud::g_CounterEntries[index];
    if (entry.flags & ui::hud::COUNTER_ENTRY_ACTIVE) {
        entry.state = ui::hud::COUNTER_STATE_OPEN;
        entry.timer = 0;
        entry.param = 0;
        entry.text.clear();
    }
}

/** Lets counter window `index` close. */
static inline void CloseCounterEntry(s32 index) {
    ui::hud::CounterEntry& entry = ui::hud::g_CounterEntries[index];
    if (entry.flags & ui::hud::COUNTER_ENTRY_ACTIVE) {
        entry.state = ui::hud::COUNTER_STATE_CLOSE;
        entry.timer = 0;
    }
}

/**
 * The balloon over the goods `index` (an item "shp%d"), with the cursor's sound. A function of its own, as
 * badgeshop's.
 */
static void OpenItemBalloon(s32 index) {
    math::Vec3 pos = math::Vec3Static::Zero();
    char name[0x20];
    std::sprintf(name, "shp%d", index);
    if (wld::fld::item::Item* p = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle()).get()) {
        pos = p->m_Position;
    }
    pos.set_y(pos.get_y() + 3.6f);
    ui::g_Manager->m_Balloon->open("Balloon_A", "ActionBalloon_buy",
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)),
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)));
    ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
    balloon->m_HasOwnPosition = true;
    balloon->m_Pos1 = pos;
    snd::se::Play("", "SE_SYS_Shop_Info_Cursor", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
}

/** Shows the balloon over the sold-out goods (the first one), without the cursor's sound. */
static void OpenSoldOutBalloon() {
    math::Vec3 pos = math::Vec3Static::Zero();
    char name[0x20];
    std::sprintf(name, "shp%d", 0);
    if (wld::fld::item::Item* p = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle()).get()) {
        pos = p->m_Position;
    }
    pos.set_y(pos.get_y() + 3.6f);
    ui::g_Manager->m_Balloon->open("Balloon_A", "ActionBalloon_access",
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)),
                                   &static_cast<const math::Vec3&>(math::Vec3(0.0f, 0.0f, 0.0f)));
    ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
    balloon->m_HasOwnPosition = true;
    balloon->m_Pos1 = pos;
}

/** The shop's process while its layout is open (the process "ShopMain"). */
static void ShopMain() {
    using namespace shop;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr || mario->m_HitObj == nullptr) {
        return;
    }

    s32 found = -1;
    if (mario->m_StatusFlags & wld::chr::STATUS_GROUND) {
        math::Vec3 pos = mario->m_Position;
        for (s32 i = 0; i < g_ShopWork.m_GoodsCount; i++) {
            char boxName[0x20];
            std::sprintf(boxName, "BB_shp%d", i);
            if (wld::fld::g_Manager->m_ColManager->isContainBoundingBox(boxName, pos, 0.0f)) {
                found = i;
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
        // FAKE: no code; keeps the settings' two reads (here for m_BalloonShown, below for m_ShellTime) from being
        // merged into one above the test.
        __builtin_assume(mario->m_StatusFlags != 0xffffffffu);
    } else {
        if (players->m_Param->m_ShellTime > 0.0f) {
            noAccess = true;
        } else if (mario->m_StopWait->isStop()) {
            noAccess = true;
        } else {
            found = -1;
        }
    }
    s32 nextCursor =
        (players->m_Param->m_BalloonShown | g_ShopWork.m_Closing) ? -1 : found;
    g_ShopWork.m_Flags |= SHOP_FLAG_DISPLAY;
    s32 prevCursor = g_ShopWork.m_StandingGoods;
    bool stopped = mario->m_StopWait->isStop();
    if (stopped) {
        noAccess = true;
    }

    if (g_ShopWork.m_Flags & SHOP_FLAG_SUB_EVENT) {
        as::Context* ctx = g_ShopWork.m_SubEvt.get();
        if (ctx == nullptr || ctx->m_State != as::Context::STATE_RUNNING) {
            g_ShopWork.m_Flags &= ~static_cast<u32>(SHOP_FLAG_SUB_EVENT);
            mario->m_StopWait->restart(mario, "Shop", false);
            // The key items are taken for good.
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_CONTACT_LENS") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_LUIGI__BOOK1") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_LUIGI__BOOK2") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_LUIGI__BOOK3") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_LUIGI__BOOK4") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_BuyItem == "ITEM_KEY_LUIGI__BOOK5") {
                g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] |= GOODS_FLAG_GONE;
            }
            if (g_ShopWork.m_GoodsFlags[g_ShopWork.m_CurrentGoods] & GOODS_FLAG_GONE) {
                ui::g_Manager->m_Explain->out(1);
            }
        }
    } else {
        u32 trig = pouch::g_PouchData->buttonTrigger;
        if (!noAccess && nextCursor >= 0 && nextCursor < g_ShopWork.m_GoodsCount &&
            !(g_ShopWork.m_GoodsFlags[nextCursor] & GOODS_FLAG_GONE)) {
            g_ShopWork.m_StandingGoods = nextCursor;
            g_ShopWork.m_CurrentGoods = nextCursor;
        } else if (!noAccess && nextCursor == 0 && (g_ShopWork.m_GoodsFlags[0] & GOODS_FLAG_SOLD_OUT)) {
            g_ShopWork.m_StandingGoods = -2;
        } else {
            g_ShopWork.m_StandingGoods = -1;
        }
        if (g_ShopWork.m_StandingGoods != -1) {
            g_ShopWork.m_Flags |= SHOP_FLAG_DISPLAY;
            if (!stopped && (trig & ui::hud::WIN_KEY_A)) {
                mario->m_StopWait->requestStop(mario, "Shop", as::ContextHandle(), true, true, 0, true, true, false, true);
                if (g_ShopWork.m_StandingGoods >= 0) {
                    as::Manager* manager = as::g_Manager;
                    g_ShopWork.m_SubEvt = manager->createNamedContext(
                        "shop_buy", manager->findScript(g_ShopWork.m_Mri07 ? "mri_07" : "evt_shop"),
                        g_ShopWork.m_Mri07 ? "void mri_07::custom_shop::buy_evt()" : "void shop::buy_evt()",
                        0, wld::fld::RUN_CTRL_SYSTEM,
                        as::CONTEXT_MAIN_THREAD);
                } else if (g_ShopWork.m_StandingGoods == -2) {
                    as::Manager* manager = as::g_Manager;
                    g_ShopWork.m_SubEvt =
                        manager->createNamedContext("shop_buy", manager->findScript("gor_01"),
                                                    "void gor_01::evt_PopSoldout()",
                                                    0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
                }
                g_ShopWork.m_StandingGoods = -1;
                g_ShopWork.m_Flags |= SHOP_FLAG_SUB_EVENT;
                g_ShopWork.m_BuyItem = "ITEM_NULL";
                // FAKE: no code; something has to follow the call here, so that its text argument is set up
                // before m_BuyItem's (as in badgeshop.cpp).
                FAKE_BARRIER();
            }
        }
    }

    // The balloon over the goods Mario stands at.
    s32 cur = g_ShopWork.m_StandingGoods;
    if (prevCursor != cur) {
        if (cur >= 0) {
            OpenItemBalloon(cur);
        } else if (cur == -2) {
            OpenSoldOutBalloon();
        } else if (!wld::fld::g_Manager->m_PlayerManager->m_Param->m_BalloonShown) {
            ui::g_Manager->m_Balloon->close();
        }
    }

    // The name window and the explanation come in with a goods and go out without one.
    if (prevCursor < 0 && g_ShopWork.m_StandingGoods >= 0) {
        s32 index = g_ShopWork.m_Windows[1];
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
        explain->m_HeldByMenu = false;
        explain->m_Shown = true;
        OpenCounterEntry(g_ShopWork.m_Windows[0]);
        OpenCounterEntry(g_ShopWork.m_Windows[1]);
    } else if (prevCursor >= 0 && g_ShopWork.m_StandingGoods < 0) {
        if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
            layer->playAnim("Shop_Normal_Name_Out", 0, false, false, false);
            if (!(g_ShopWork.m_Flags & SHOP_FLAG_SUB_EVENT)) {
                layer->queueAnim("Shop_Normal_Name_Hide", 0);
            }
            if (!(g_ShopWork.m_Flags & SHOP_FLAG_SUB_EVENT)) {
                snd::se::Play("", "SE_SYS_Shop_Info_Out", snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
            }
        }
        if (!(g_ShopWork.m_Flags & SHOP_FLAG_SUB_EVENT)) {
            ui::g_Manager->m_Explain->out(0);
        }
        CloseCounterEntry(g_ShopWork.m_Windows[0]);
        CloseCounterEntry(g_ShopWork.m_Windows[1]);
    }

    if (nextCursor == -1 && !noAccess) {
        ui::g_Manager->m_Explain->out(0);
    }
    // The goods taken stay hidden.
    for (s64 i = 0; i < g_ShopWork.m_GoodsCount; i++) {
        char name[0x20];
        std::sprintf(name, "shp%d", static_cast<s32>(i));
        wld::fld::item::ItemHandle item = wld::fld::item::GetHandle(name, wld::fld::item::ItemHandle());
        wld::fld::item::Item* p = item.get();
        if (p != nullptr && p->isVisible() && (g_ShopWork.m_GoodsFlags[i] & GOODS_FLAG_GONE)) {
            p->hide();
        }
    }
    name_disp_all();
    UpdateShopInfo2();
}

/**
 * Starts the shop's layout: the info panels, the price units and the processes "ShopMain" and, for a shop
 * with goods on map objects (`usu` false), "ItemLctMain".
 */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) void UIStartLayout(bool usu) {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & ~ui::hud::STATUS_CLOSE_PENDING) |
                                      ui::hud::STATUS_COIN_HOLD | ui::hud::STATUS_OPEN_PENDING;
        ui::hud::g_StatusWork.stayFrames = 1.0f;
    }
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr) {
        layer->show();
        layer->playAnim("Shop_Normal_Name_Hide", 0, false, false, false);
        layer->playAnim("Shop_Normal_Layout_TokenOff", 1, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_In", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
        shop::name_disp_all();
    }
    sys::proc::g_Manager->CreateFunctionChild("ShopMain", 0, ShopMain);
    if (!usu) {
        sys::proc::g_Manager->CreateFunctionChild("ItemLctMain", 0x27, ItemLctMain);
    }
}

/** The process called `name` in either list, or null. */
// FAKE: looks the process up a second time instead of using the first result again.
static inline sys::proc::Proc* FindProcNoCse(sys::proc::Manager* mgr, const char* name) {
    if (!mgr->m_Lists[0].empty()) {
        const char* n = name;
        FAKE_VALUE(n);
        for (sys::proc::Proc& proc : mgr->m_Lists[0]) {
            if (std::strcmp(proc.m_Name, n) == 0) {
                return &proc;
            }
        }
    }
    if (!mgr->m_Lists[1].empty()) {
        const char* n = name;
        // FAKE: no code; from here on the compiler may not use what it knew about `n`.
        FAKE_VALUE(n);
        for (sys::proc::Proc& proc : mgr->m_Lists[1]) {
            const char* s = proc.m_Name;
            if (std::strcmp(s ? s : "", n) == 0) {
                return &proc;
            }
        }
    }
    return nullptr;
}

/** Ends the shop's layout and its processes. */
void UIEndLayout(bool usu) {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags =
            (ui::hud::g_StatusWork.flags & ~(ui::hud::STATUS_COIN_HOLD | ui::hud::STATUS_OPEN_PENDING)) |
            ui::hud::STATUS_CLOSE_PENDING;
    }
    if (ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal")) {
        layer->playPartAnim("Lct_Info_Shop_01", "Info_Shop_Out", 0, false, false, false);
        layer->playPartAnim("Lct_Info_Shop_02", "Info_Shop_Out", 0, false, false, false);
        const char* anim = layer->getPartAnimName("Lct_Info_Shop_03", 0);
        if (strcmp(anim, "Info_Shop_Hide") != 0 && strcmp(anim, "Info_Shop_Out") != 0) {
            layer->playPartAnim("Lct_Info_Shop_03", "Info_Shop_Out", 0, false, false, false);
        }
        for (s32 i = 0; i < 10; i++) {
            std::string name = std::move(std::to_string(i).insert(0, "Unit_Price"));
            ui::Layer* price = ui::g_Manager->findBind(name.c_str());
            if (price != nullptr && !price->m_Parts.empty()) {
                price->playAnim("Unit_Price_Out", 0, false, false, false);
            }
        }
    }
    if (sys::proc::g_Manager->find("ShopMain") != nullptr) {
        if (sys::proc::Proc* proc = FindProcNoCse(sys::proc::g_Manager, "ShopMain")) {
            sys::proc::g_Manager->release(proc);
        }
        if (!usu) {
            if (sys::proc::Proc* proc = sys::proc::g_Manager->find("ItemLctMain")) {
                sys::proc::g_Manager->release(proc);
            }
        }
    }
}

/** The name window: the name of the goods the cursor is on. */
static void NameWinDisp(ui::hud::CounterEntry* win) {
    shop::UpdateShopInfo1();
    shop::UpdateShopInfo2();
    shop::GoodsInfo& goods = shop::g_ShopWork.m_Goods[shop::g_ShopWork.m_CurrentGoods];
    const char* name = FindItemData(goods.m_ItemNo.c_str())->labelName;
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr) {
        layer->setText("Txt_Name", "Shop_01", name, nullptr, nullptr, nullptr);
    }
}

/** The list window: the page keys move its first row by two (as badgeshop's). */
static void ListWinMain(ui::hud::CounterEntry* win) {
    if ((win->flags & ui::hud::COUNTER_ENTRY_ANIMATING) != 0) {
        return;
    }
    if (win->text.empty()) {
        win->lines = 1;
        return;
    }
    if (win->lines <= 2) {
        return;
    }
    u32 trigger = pouch::g_PouchData->stickTrigger;
    s32 cursor;
    if ((trigger & ui::hud::WIN_KEY_SUBSTICK_UP) != 0) {
        cursor = win->scroll - 2 < 0 ? 0 : win->scroll - 2;
    } else if ((trigger & ui::hud::WIN_KEY_SUBSTICK_DOWN) != 0) {
        if (static_cast<s32>((win->lines + 1u) / 2 - 1) <= (win->scroll + 1) / 2) {
            return;
        }
        cursor = win->scroll + 2;
    } else {
        return;
    }
    win->scroll = cursor;
}

/** The help text, as UTF-8. */
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];
namespace msg {
namespace pm2 {
/** Puts message `label` as UTF-8 into g_HelpText, or empties it for none. */
void SetHelpText(const char* label);
}  // namespace pm2
}  // namespace msg

/** The list window's display: the help of the goods, and the explanation window with its BP. */
static void ListWinDisp(ui::hud::CounterEntry* win) {
    shop::GoodsInfo& goods = shop::g_ShopWork.m_Goods[shop::g_ShopWork.m_CurrentGoods];
    const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(goods.m_ItemNo.c_str());
    msg::pm2::SetHelpText(data->contentsLabel);
    win->text.assign(g_HelpText);
    ui::hud::Explain* explain = ui::g_Manager->m_Explain;
    if (explain != nullptr && !explain->m_HeldByMenu) {
        explain->m_NeedBp = static_cast<u32>(data->kind - 13) < 6 ? data->needBp : -1;
        explain->m_ShowHands = true;
        explain->m_ShowShine = false;
        explain->setTexts(data, data->contentsLabel, "", "");
        explain->updateTexts();
    }
}

/** The point window: the shop points shown run to the pouch's (as badgeshop's). */
static void PointWinDisp(ui::hud::CounterEntry* win) {
    if ((win->flags & ui::hud::COUNTER_ENTRY_ANIMATING) != 0) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    // The three matrices are not used; the calls only set up the static they return.
    IdentityMatrix();
    IdentityMatrix();
    IdentityMatrix();
    s32 diff = pouch->shopPoint - shop::g_ShopWork.m_PointShown;
    if (diff != 0) {
        bool far = static_cast<u32>(diff + 9) > 18;
        s32 step = shop::g_ShopWork.m_PointShown < pouch->shopPoint ? 1 : -1;
        if (far) {
            step = diff / 10;
        }
        shop::g_ShopWork.m_PointShown += step;
    }
}

namespace shop {
inline void PrintPriceText(msg::TextWriter* writer, const char16_t* text, s32 length);
}  // namespace shop

/**
 * Fills the shop point window: the rewards (Unit_ShopPoint_Done, _Yet, _Default by whether they are taken or
 * reached), their names ("Txt_Name") and points ("Txt_Point"), the windows "Wdw_ShopPoint_01"/"_02", then
 * plays "Wdw_ShopPoint_In".
 */
static void SetupShopPointWindow(ui::Layer* layer) {
    for (s32 i = 0; i < 10; i++) {
        std::string part("Lct_");
        s32 number = i + 1;
        if (i != 9) {
            part += "0";
        }
        part += std::to_string(number);

        const shop::ShopPointItem& item = shop::g_ShopPointItems[i];
        s32 point = item.m_Point;
        const char* anim;
        if ((pouch::g_PouchData->shopPointExchanged >> i) & 1) {
            anim = "Unit_ShopPoint_Done";
        } else if (point > pouch::g_PouchData->shopPoint) {
            anim = "Unit_ShopPoint_Default";
        } else {
            anim = "Unit_ShopPoint_Yet";
        }
        layer->playPartAnim(part.c_str(), anim, 0, false, false, false);

        const char* label = FindItemData(item.m_ItemId.c_str())->labelName;
        {
            msg::pm2::InsertValues values;
            values[0] = label;
            char16_t buf[0x40];
            size_t len = msg::pm2::ExpandText(values, buf, 0x80, "Wdw_ShopPoint_02");
            ui::UI* ui = layer->findUI(part.c_str(), "Txt_Name");
            msg::TextWriter writer(*ui->m_TextPane.get()->m_Writer.get());
            writer.StartPrint();
            writer.resetCursor();
            msg::SetTextStyle(&writer, "Wdw_ShopPoint_02");
            shop::PrintPriceText(&writer, buf, static_cast<s32>(len));
            writer.EndPrint();
        }
        {
            msg::pm2::InsertValues values;
            values.values[0] = point;
            char16_t buf[0x40];
            size_t len = msg::pm2::ExpandText(values, buf, 0x80, "Wdw_ShopPoint_01");
            ui::UI* ui = layer->findUI(part.c_str(), "Txt_Point");
            msg::TextWriter writer(*ui->m_TextPane.get()->m_Writer.get());
            writer.StartPrint();
            writer.resetCursor();
            msg::SetTextStyle(&writer, "Wdw_ShopPoint_01");
            shop::PrintPriceText(&writer, buf, static_cast<s32>(len));
            writer.EndPrint();
        }
    }
    layer->playAnim("Wdw_ShopPoint_In", 0, false, false, false);
}

namespace shop {

/** Prints `length` units of `text` from the writer's cursor, through a copy of its base writer. */
inline void PrintPriceText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** Writes `price` with the message "Shop_00" into the "Txt_Price" pane of `layer` (as badgeshop's). */
static void SetPriceText(ui::Layer* layer, s32 price) {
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

}  // namespace shop

/** Runs `layout` for the item "shp0" if it is there, then ends the native. */
static void UIStart() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIStartLayout(false);
    }
    as::Context::current()->done();
}

/** Shows the shop's display, for the map group usu. */
static void UIStart_usu() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIStartLayout(true);
    }
    as::Context::current()->done();
}

/** Hides the shop's display. */
static void UIEnd() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIEndLayout(false);
    }
    as::Context::current()->done();
}

/** Hides the shop's display, for the map group usu. */
static void UIEnd_usu() {
    if (wld::fld::item::GetHandle("shp0", wld::fld::item::ItemHandle()).get() != nullptr) {
        UIEndLayout(true);
    }
    as::Context::current()->done();
}

/** Shows or hides the display's part for left items. */
static void UIDepositMode(bool flag) {
    ui::Layer* layer = ui::g_Manager->findBind("Shop_Normal");
    if (layer != nullptr) {
        layer->playPartAnim("Lct_Info_Shop_03", flag ? "Info_Shop_In" : "Info_Shop_Out", 0, false, false, false);
    }
    as::Context::current()->done();
}

/** Writes the three parts of the shop's display again. */
static void UIUpdate() {
    shop::UpdateShopInfo1();
    shop::UpdateShopInfo2();
    shop::UpdateShopInfo3();
}

/** Hides the prices on the goods. */
static void UIHidePrice() {
    shop::g_ShopWork.m_PriceVisible = false;
    shop::DispUnitPrice(false);
    as::Context::current()->done();
}

/** Shows the prices on the goods. */
static void UIShowPrice() {
    shop::g_ShopWork.m_PriceVisible = true;
    shop::DispUnitPrice(true);
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_SHOP_MSG_KIND_AreYouOk("shop", "const as_s32 SHOP_MSG_KIND_AreYouOk", &shop::SHOP_MSG_KIND_AreYouOk);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveNoMoney("shop", "const as_s32 SHOP_MSG_KIND_YouHaveNoMoney", &shop::SHOP_MSG_KIND_YouHaveNoMoney);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull", &shop::SHOP_MSG_KIND_YouHaveFull);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Thanks("shop", "const as_s32 SHOP_MSG_KIND_Thanks", &shop::SHOP_MSG_KIND_Thanks);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Welcome("shop", "const as_s32 SHOP_MSG_KIND_Welcome", &shop::SHOP_MSG_KIND_Welcome);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PushA("shop", "const as_s32 SHOP_MSG_KIND_PushA", &shop::SHOP_MSG_KIND_PushA);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoSellItem("shop", "const as_s32 SHOP_MSG_KIND_NoSellItem", &shop::SHOP_MSG_KIND_NoSellItem);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatDoYouSell("shop", "const as_s32 SHOP_MSG_KIND_WhatDoYouSell", &shop::SHOP_MSG_KIND_WhatDoYouSell);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_AreYouOk2("shop", "const as_s32 SHOP_MSG_KIND_AreYouOk2", &shop::SHOP_MSG_KIND_AreYouOk2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoSellAnd("shop", "const as_s32 SHOP_MSG_KIND_NoSellAnd", &shop::SHOP_MSG_KIND_NoSellAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SellAnd("shop", "const as_s32 SHOP_MSG_KIND_SellAnd", &shop::SHOP_MSG_KIND_SellAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Sell("shop", "const as_s32 SHOP_MSG_KIND_Sell", &shop::SHOP_MSG_KIND_Sell);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoKeepItem("shop", "const as_s32 SHOP_MSG_KIND_NoKeepItem", &shop::SHOP_MSG_KIND_NoKeepItem);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SorryNoKeep("shop", "const as_s32 SHOP_MSG_KIND_SorryNoKeep", &shop::SHOP_MSG_KIND_SorryNoKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatDoYouKeep("shop", "const as_s32 SHOP_MSG_KIND_WhatDoYouKeep", &shop::SHOP_MSG_KIND_WhatDoYouKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Keep("shop", "const as_s32 SHOP_MSG_KIND_Keep", &shop::SHOP_MSG_KIND_Keep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_KeepAnd("shop", "const as_s32 SHOP_MSG_KIND_KeepAnd", &shop::SHOP_MSG_KIND_KeepAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NotKeep("shop", "const as_s32 SHOP_MSG_KIND_NotKeep", &shop::SHOP_MSG_KIND_NotKeep);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull2("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull2", &shop::SHOP_MSG_KIND_YouHaveFull2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_WhatReturn("shop", "const as_s32 SHOP_MSG_KIND_WhatReturn", &shop::SHOP_MSG_KIND_WhatReturn);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Return("shop", "const as_s32 SHOP_MSG_KIND_Return", &shop::SHOP_MSG_KIND_Return);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ReturnAnd("shop", "const as_s32 SHOP_MSG_KIND_ReturnAnd", &shop::SHOP_MSG_KIND_ReturnAnd);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SeeYou("shop", "const as_s32 SHOP_MSG_KIND_SeeYou", &shop::SHOP_MSG_KIND_SeeYou);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Menu("shop", "const as_s32 SHOP_MSG_KIND_Menu", &shop::SHOP_MSG_KIND_Menu);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YesNo("shop", "const as_s32 SHOP_MSG_KIND_YesNo", &shop::SHOP_MSG_KIND_YesNo);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointCheck("shop", "const as_s32 SHOP_MSG_KIND_PointCheck", &shop::SHOP_MSG_KIND_PointCheck);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchange("shop", "const as_s32 SHOP_MSG_KIND_PointExchange", &shop::SHOP_MSG_KIND_PointExchange);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchangeNG("shop", "const as_s32 SHOP_MSG_KIND_PointExchangeNG", &shop::SHOP_MSG_KIND_PointExchangeNG);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchange2("shop", "const as_s32 SHOP_MSG_KIND_PointExchange2", &shop::SHOP_MSG_KIND_PointExchange2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_PointExchangeNG2("shop", "const as_s32 SHOP_MSG_KIND_PointExchangeNG2", &shop::SHOP_MSG_KIND_PointExchangeNG2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_FirstShpping("shop", "const as_s32 SHOP_MSG_KIND_FirstShpping", &shop::SHOP_MSG_KIND_FirstShpping);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPointHelp("shop", "const as_s32 SHOP_MSG_KIND_ShopPointHelp", &shop::SHOP_MSG_KIND_ShopPointHelp);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPointHelpLoop("shop", "const as_s32 SHOP_MSG_KIND_ShopPointHelpLoop", &shop::SHOP_MSG_KIND_ShopPointHelpLoop);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopNext("shop", "const as_s32 SHOP_MSG_KIND_ShopNext", &shop::SHOP_MSG_KIND_ShopNext);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_ShopPoint999("shop", "const as_s32 SHOP_MSG_KIND_ShopPoint999", &shop::SHOP_MSG_KIND_ShopPoint999);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Request("shop", "const as_s32 SHOP_MSG_KIND_Request", &shop::SHOP_MSG_KIND_Request);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_OneMore("shop", "const as_s32 SHOP_MSG_KIND_OneMore", &shop::SHOP_MSG_KIND_OneMore);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_Welcome2("shop", "const as_s32 SHOP_MSG_KIND_Welcome2", &shop::SHOP_MSG_KIND_Welcome2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_SorryNoKeep2("shop", "const as_s32 SHOP_MSG_KIND_SorryNoKeep2", &shop::SHOP_MSG_KIND_SorryNoKeep2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NoKeepItem2("shop", "const as_s32 SHOP_MSG_KIND_NoKeepItem2", &shop::SHOP_MSG_KIND_NoKeepItem2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_YouHaveFull3("shop", "const as_s32 SHOP_MSG_KIND_YouHaveFull3", &shop::SHOP_MSG_KIND_YouHaveFull3);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_NotKeep2("shop", "const as_s32 SHOP_MSG_KIND_NotKeep2", &shop::SHOP_MSG_KIND_NotKeep2);
static as::RegisterGlobalProperty s_SHOP_MSG_KIND_FirstTo("shop", "const as_s32 SHOP_MSG_KIND_FirstTo", &shop::SHOP_MSG_KIND_FirstTo);
static as::RegisterGlobalProperty s_SHOP_POINT_MAX("shop", "as_s32 SHOP_POINT_MAX", &shop::SHOP_POINT_MAX);
static as::RegisterObjectType s_Type_ShopperInfo("shop", "ShopperInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_ShopperInfo_Factory("shop", "ShopperInfo", asFUNCTIONPR(CreateShopperInfo, (), ShopperInfo*), "ShopperInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ShopperInfo_Factory2("shop", "ShopperInfo", asFUNCTIONPR(CreateShopperInfo, (as::string, as::string, as::string, CScriptArray*), ShopperInfo*), "ShopperInfo@ f(string name, string fook_evt, string buy_evt, array<string>@ msg_label)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ShopperInfo_AddRef("shop", "ShopperInfo", asMETHOD(ShopperInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_ShopperInfo_Release("shop", "ShopperInfo", asMETHOD(ShopperInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_ShopperInfo_name("shop", "ShopperInfo", "string name", 0x0);
static as::RegisterObjectProperty s_ShopperInfo_fook_evt("shop", "ShopperInfo", "string fook_evt", 0x18);
static as::RegisterObjectProperty s_ShopperInfo_buy_evt("shop", "ShopperInfo", "string buy_evt", 0x30);
static as::RegisterObjectProperty s_ShopperInfo_msg_label("shop", "ShopperInfo", "array<string> msg_label", 0x48);
static as::RegisterObjectType s_Type_ObjInfo("shop", "ObjInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_ObjInfo_Factory("shop", "ObjInfo", asFUNCTIONPR(CreateObjInfo, (), ObjInfo*), "ObjInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ObjInfo_Factory2("shop", "ObjInfo", asFUNCTIONPR(CreateObjInfo, (as::string), ObjInfo*), "ObjInfo@ f(string mapobj)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_ObjInfo_AddRef("shop", "ObjInfo", asMETHOD(ObjInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_ObjInfo_Release("shop", "ObjInfo", asMETHOD(ObjInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_ObjInfo_mapobj("shop", "ObjInfo", "string mapobj", 0x0);
static as::RegisterObjectType s_Type_GoodsInfo("shop", "GoodsInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_GoodsInfo_Factory("shop", "GoodsInfo", asFUNCTIONPR(CreateGoodsInfo, (), GoodsInfo*), "GoodsInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_GoodsInfo_Factory2("shop", "GoodsInfo", asFUNCTIONPR(CreateGoodsInfo, (as::string, s32, bool), GoodsInfo*), "GoodsInfo@ f(string item_no, int sell_price, bool sold_out=false)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_GoodsInfo_AddRef("shop", "GoodsInfo", asMETHOD(GoodsInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_GoodsInfo_Release("shop", "GoodsInfo", asMETHOD(GoodsInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_GoodsInfo_item_no("shop", "GoodsInfo", "string item_no", 0x0);
static as::RegisterObjectProperty s_GoodsInfo_sell_price("shop", "GoodsInfo", "int sell_price", 0x18);
static as::RegisterObjectType s_Type_TradeGoodsInfo("shop", "TradeGoodsInfo", 0x0, 0x1);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Factory("shop", "TradeGoodsInfo", asFUNCTIONPR(CreateTradeGoodsInfo, (), TradeGoodsInfo*), "TradeGoodsInfo@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Factory2("shop", "TradeGoodsInfo", asFUNCTIONPR(CreateTradeGoodsInfo, (as::string, s32, s32), TradeGoodsInfo*), "TradeGoodsInfo@ f(string item_no, int trade_price, int original_trade_price)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_AddRef("shop", "TradeGoodsInfo", asMETHOD(TradeGoodsInfo, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_TradeGoodsInfo_Release("shop", "TradeGoodsInfo", asMETHOD(TradeGoodsInfo, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectProperty s_TradeGoodsInfo_item_no("shop", "TradeGoodsInfo", "string item_no", 0x0);
static as::RegisterObjectProperty s_TradeGoodsInfo_trade_price("shop", "TradeGoodsInfo", "int trade_price", 0x18);
static as::RegisterObjectProperty s_TradeGoodsInfo_original_trade_price("shop", "TradeGoodsInfo", "int original_trade_price", 0x1c);
static as::RegisterGlobalFunction s_Setup("shop", asFUNCTION(Setup), "void Setup(array<ObjInfo@>@ obj_list, const string& goods_list, ShopperInfo@ shopper, const string& trade_list, const string& house_mobj_id=\"\")");
static as::RegisterGlobalFunction s_Mri07Setup("shop", asFUNCTION(Mri07Setup), "void Mri07Setup(array<ObjInfo@>@ obj_list, const string& goods_list, ShopperInfo@ shopper, const string& trade_list, const string& house_mobj_id=\"\")");
static as::RegisterGlobalFunction s_DisplayOff("shop", asFUNCTION(DisplayOff), "void DisplayOff()");
static as::RegisterGlobalFunction s_DisplayOnSelectMsg("shop", asFUNCTION(DisplayOnSelectMsg), "void DisplayOnSelectMsg()");
static as::RegisterGlobalFunction s_DisplayOffSelectMsg("shop", asFUNCTION(DisplayOffSelectMsg), "void DisplayOffSelectMsg()");
static as::RegisterGlobalFunction s_GetShopperName("shop", asFUNCTION(GetShopperName), "string GetShopperName()");
static as::RegisterGlobalFunction s_GetValue("shop", asFUNCTION(GetValue), "void GetValue(string& namemsglabel, string& item_no, as_s32& sell_price)");
static as::RegisterGlobalFunction s_GetShopMessage("shop", asFUNCTION(GetShopMessage), "string GetShopMessage(int kind)");
static as::RegisterGlobalFunction s_SetBuyItem("shop", asFUNCTION(SetBuyItem), "void SetBuyItem(const string& item_id)");
static as::RegisterGlobalFunction s_SetFookEventFunc("shop", asFUNCTION(SetFookEventFunc), "void SetFookEventFunc(const string& func)");
static as::RegisterGlobalFunction s_GetFookEventFunc("shop", asFUNCTION(GetFookEventFunc), "string GetFookEventFunc()");
static as::RegisterGlobalFunction s_GetBuyEventFunc("shop", asFUNCTION(GetBuyEventFunc), "string GetBuyEventFunc()");
static as::RegisterGlobalFunction s_FindShopPoint("shop", asFUNCTION(FindShopPoint), "int FindShopPoint(string& item_id)");
static as::RegisterGlobalFunction s_CheckShopPoint("shop", asFUNCTION(CheckShopPoint), "bool CheckShopPoint(string& item_id, string& item_name)");
static as::RegisterGlobalFunction s_ShopPointItem("shop", asFUNCTION(ShopPointItem), "void ShopPointItem(int point, string& item_id, string& item_name)");
static as::RegisterGlobalFunction s_ExchangeShopPoint("shop", asFUNCTION(ExchangeShopPoint), "void ExchangeShopPoint()");
static as::RegisterGlobalFunction s_GetShopPoint("shop", asFUNCTION(GetShopPoint), "as_s32 GetShopPoint()");
static as::RegisterGlobalFunction s_AddShopPoint("shop", asFUNCTION(AddShopPoint), "void AddShopPoint(int point, as_s64 time_mri_07, as_s64 time_usu_01, as_s64 time_rsh_03)");
static as::RegisterGlobalFunction s_ResetShopPoint("shop", asFUNCTION(ResetShopPoint), "void ResetShopPoint()");
static as::RegisterGlobalFunction s_ArrangeDatabase("shop", asFUNCTION(ArrangeDatabase), "void ArrangeDatabase()");
static as::RegisterGlobalFunction s_RestoreDatabase("shop", asFUNCTION(RestoreDatabase), "void RestoreDatabase()");
static as::RegisterGlobalFunction s_GetNamePrice("shop", asFUNCTION(GetNamePrice), "void GetNamePrice(const string& item_id, string& namemsglabel, as_s32& sell_price, as_s32& trade_price, as_s32& need_bp)");
static as::RegisterGlobalFunction s_GetNamePricestarBp("shop", asFUNCTION(GetNamePricestarBp), "void GetNamePricestarBp(const string& item_id, string& namemsglabel, as_s32& trade_price, as_s32& batch_point)");
static as::RegisterGlobalFunction s_Close("shop", asFUNCTION(Close), "void Close()");
static as::RegisterGlobalFunction s_ShopList("shop", asFUNCTION(ShopList), "void ShopList()");
static as::RegisterGlobalFunction s_UIStart("shop", asFUNCTION(UIStart), "void UIStart()");
static as::RegisterGlobalFunction s_UIStart_usu("shop", asFUNCTION(UIStart_usu), "void UIStart_usu()");
static as::RegisterGlobalFunction s_UIEnd("shop", asFUNCTION(UIEnd), "void UIEnd()");
static as::RegisterGlobalFunction s_UIEnd_usu("shop", asFUNCTION(UIEnd_usu), "void UIEnd_usu()");
static as::RegisterGlobalFunction s_UIDepositMode("shop", asFUNCTION(UIDepositMode), "void UIDepositMode(bool flag)");
static as::RegisterGlobalFunction s_UIUpdate("shop", asFUNCTION(UIUpdate), "void UIUpdate()");
static as::RegisterGlobalFunction s_UIHidePrice("shop", asFUNCTION(UIHidePrice), "void UIHidePrice()");
static as::RegisterGlobalFunction s_UIShowPrice("shop", asFUNCTION(UIShowPrice), "void UIShowPrice()");
