// The script namespace `housedoor`: house doors, their fades and what they show or hide.

#include <cstring>
#include <functional>
#include <list>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "dbg/mobj_key.h"
#include "fs/crc32.h"
#include "fs/gfx_file.h"
#include "gfx/anim/anim_set.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "wld/chr/chr.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/manager.h"
#include "wld/res/res.h"


// The script type housedoor::HouseDoorData: a record of the field's house door table
// (wld::fld::data::s_data, 0x60 bytes each); the script reaches its fields by offset.
struct HouseDoorData {
    const char* houseId;
    u8 pad_8[0x60 - 0x8];
};

// The record of the house `house_id`, or the first one.
static HouseDoorData* FindHouseDoorData(as::string house_id) {
    fs::ElfFile* file = g_Wld->m_HouseDoorData.getAs<wld::res::ResElf>()->m_File;
    const s32* num = static_cast<const s32*>(file->getSymbol("wld::fld::data::s_data_num"));
    HouseDoorData* data = static_cast<HouseDoorData*>(file->getSymbol("wld::fld::data::s_data"));
    HouseDoorData* house = data;
    for (s32 i = 0; i < *num; i++, house++) {
        if (std::strcmp(house->houseId, house_id.c_str()) == 0) {
            return house;
        }
    }
    return data;
}

// Masks or unmasks every dispos of a house from the graphics filter (0x7100aa1cb0).
void SetMaskFromGfxFilterAllDispos(const as::string& houseId, bool mask);

namespace {
// Sets the intensity of a house's light (0x7100aa24d0); an empty light name stands for all of them.
void lightSetting(const as::string& houseId, const as::string& lightName, f32 intensity);
}  // namespace

// The map objects that are set up and not removed (the natives build the list each time).
static inline std::list<wld::fld::mobj::Mobj*> GetMobjList() {
    auto& chrList = wld::fld::g_Manager->m_MobjManager->m_ChrList;
    std::list<wld::fld::mobj::Mobj*> list;
    for (wld::chr::Chr& chr : chrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            list.push_back(wld::chr::DynamicCast<wld::fld::mobj::Mobj>(&chr));
        }
    }
    return list;
}

// The items that are set up and not removed.
static inline std::list<wld::fld::item::Item*> GetItemList() {
    auto& chrList = wld::fld::g_Manager->m_ItemManager->m_ChrList;
    std::list<wld::fld::item::Item*> list;
    for (wld::chr::Chr& chr : chrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            list.push_back(wld::chr::DynamicCast<wld::fld::item::Item>(&chr));
        }
    }
    return list;
}

// Whether `chr` is shown as the house doors see it: visible, and not riding on something whose
// visibility it takes.
static inline bool IsHouseVisible(wld::chr::Chr* chr) {
    return chr->isVisible() && (chr->m_Ride == nullptr || chr->m_Ride->ignoreVisible);
}

// The model object a character shows now, or null.
static inline gfx::models::DefaultObj* GetCurrentObj(wld::chr::Chr* chr) {
    return chr->m_ModelLoads.m_Model->getCurrentObj();
}

#define SKIP_UNLESS_FOLLOWER(mobj, rootName, group)                                                         \
    dbg::mobj::ObjectKey* dispos = (mobj)->m_Dispos;                                                        \
    if (dispos == nullptr || dispos->followName == nullptr || (rootName) != dispos->followName) {           \
        continue;                                                                                           \
    }                                                                                                       \
    if (!(group).empty() && as::string(dispos->disposId).find(group) == as::string::npos) {                 \
        continue;                                                                                           \
    }

// One more hide of `chr` by a house door.
static inline void HideByHouse(wld::chr::Chr* chr) {
    chr->m_HouseDoorRefCnt++;
    chr->clearHouseOut();
}

// One hide of `chr` taken back; shown again once none is left.
static inline void ShowByHouse(wld::chr::Chr* chr) {
    s32 count = chr->m_HouseDoorRefCnt--;
    if (count - 1 == 0 || count < 1) {
        chr->setHouseOut();
        chr->m_HouseDoorRefCnt = 0;
    }
}

// Keeps picture filters from changing everything placed in a house.
static void MaskFromGfxFilterAllDispos(const as::string& houseId) {
    SetMaskFromGfxFilterAllDispos(houseId, true);
    as::Context::current()->done();
}

// Lets picture filters change everything placed in a house again.
static void UnmaskFromGfxFilterAllDispos(const as::string& houseId) {
    SetMaskFromGfxFilterAllDispos(houseId, false);
    as::Context::current()->done();
}

// Keeps picture filters from changing the objects that follow `root`. With `group` only those whose
// id contains it.
// 0x7100a9e740
static void MaskFromGfxFilterHouseFollow(wld::fld::mobj::MobjHandle root, const as::string& group) {
    as::string rootName(root.get()->m_Name);
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        SKIP_UNLESS_FOLLOWER(mobj, rootName, group);
        if (gfx::models::DefaultObj* model = GetCurrentObj(mobj)) {
            model->m_MaskFromGfxFilter = true;
        }
    }
    as::Context::current()->done();
}

// Lets picture filters change the objects that follow `root` again. With `group` only those whose
// id contains it.
// 0x7100a9eab0
static void UnmaskFromGfxFilterHouseFollow(wld::fld::mobj::MobjHandle root, const as::string& group) {
    as::string rootName(root.get()->m_Name);
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        SKIP_UNLESS_FOLLOWER(mobj, rootName, group);
        if (gfx::models::DefaultObj* model = GetCurrentObj(mobj)) {
            model->m_MaskFromGfxFilter = false;
        }
    }
    as::Context::current()->done();
}

// Hides what stands outside the house `houseId` (its own dispos, `house` and a shop's wares
// stay), and turns the map's other bounding shapes off.
// 0x7100a9ee10
static void HideHouseExcept(const as::string& houseId, wld::fld::mobj::MobjHandle house) {
    gfx::g_Manager->m_GobjManager->m_DrawsModel = false;

    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (as::string(mobj->m_Name) == houseId) {
            continue;
        }
        if (mobj == house.get()) {
            continue;
        }
        if (IsHouseVisible(mobj) && mobj->m_HouseId != houseId.c_str()) {
            HideByHouse(mobj);
        }
    }

    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc != nullptr && IsHouseVisible(npc) && npc->m_HouseId != houseId.c_str()) {
            HideByHouse(npc);
        }
    }

    bool isShopBadge = houseId.find(as::string("_ShopBadge")) != as::string::npos;
    bool isShop = !isShopBadge && houseId.find(as::string("_Shop")) != as::string::npos;
    std::list<wld::fld::item::Item*> items = GetItemList();
    for (wld::fld::item::Item* item : items) {
        if (item == nullptr || !IsHouseVisible(item)) {
            continue;
        }
        // The wares of a shop stay with the shop.
        if (isShop && as::string(item->m_Name).find(as::string("shp")) != as::string::npos) {
            continue;
        }
        if (isShopBadge && as::string(item->m_Name).find(as::string("bdg")) != as::string::npos) {
            continue;
        }
        if (item->m_HouseId != houseId.c_str()) {
            HideByHouse(item);
        }
    }

    for (wld::fld::col::Manager::Entry& entry : wld::fld::col::g_Manager->m_Entries) {
        if (entry.m_Shape != nullptr && entry.m_Label != houseId.c_str()) {
            entry.m_Shape->m_Enabled = false;
        }
    }
    as::Context::current()->done();
}

// Hides what stands inside the house `houseId` (but `house`) and turns its bounding shapes off.
// 0x7100a9f6f0
static void HideHouseOnly(const as::string& houseId, wld::fld::mobj::MobjHandle house) {
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (as::string(mobj->m_Name) == houseId) {
            continue;
        }
        if (mobj == house.get()) {
            continue;
        }
        if (IsHouseVisible(mobj) && mobj->m_HouseId == houseId.c_str()) {
            HideByHouse(mobj);
        }
    }

    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc != nullptr && IsHouseVisible(npc) && npc->m_HouseId == houseId.c_str()) {
            HideByHouse(npc);
        }
    }

    bool isShopBadge = houseId.find(as::string("_ShopBadge")) != as::string::npos;
    bool isShop = !isShopBadge && houseId.find(as::string("_Shop")) != as::string::npos;
    std::list<wld::fld::item::Item*> items = GetItemList();
    for (wld::fld::item::Item* item : items) {
        if (item == nullptr || !IsHouseVisible(item)) {
            continue;
        }
        if (isShop && as::string(item->m_Name).find(as::string("shp")) != as::string::npos) {
            continue;
        }
        if (isShopBadge && as::string(item->m_Name).find(as::string("bdg")) != as::string::npos) {
            continue;
        }
        if (item->m_HouseId == houseId.c_str()) {
            HideByHouse(item);
        }
    }

    for (wld::fld::col::Manager::Entry& entry : wld::fld::col::g_Manager->m_Entries) {
        if (entry.m_Shape != nullptr && entry.m_Label == houseId.c_str()) {
            entry.m_Shape->m_Enabled = false;
        }
    }
    as::Context::current()->done();
}

// Takes back a hide of what stands outside the house `houseId`; `gobj_show` draws the map's
// graphics objects again.
// 0x7100a9ffb0
static void ShowHouseExcept(const as::string& houseId, bool gobj_show) {
    if (gobj_show) {
        gfx::g_Manager->m_GobjManager->m_DrawsModel = true;
    }

    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (mobj != nullptr && IsHouseVisible(mobj) && mobj->m_HouseId != houseId.c_str()) {
            ShowByHouse(mobj);
        }
    }

    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc != nullptr && IsHouseVisible(npc) && npc->m_HouseId != houseId.c_str()) {
            ShowByHouse(npc);
        }
    }

    std::list<wld::fld::item::Item*> items = GetItemList();
    for (wld::fld::item::Item* item : items) {
        if (item != nullptr && IsHouseVisible(item) && item->m_HouseId != houseId.c_str()) {
            ShowByHouse(item);
        }
    }
    as::Context::current()->done();
}

// Shows what stands inside the house `houseId` at once and turns its bounding shapes on.
// 0x7100aa0530
static void ShowHouseOnly(const as::string& houseId) {
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (mobj != nullptr && IsHouseVisible(mobj) && mobj->m_HouseId == houseId.c_str()) {
            mobj->setHouseOut();
            mobj->m_HouseDoorRefCnt = 0;
        }
    }

    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc != nullptr && IsHouseVisible(npc) && npc->m_HouseId == houseId.c_str()) {
            npc->setHouseOut();
            npc->m_HouseDoorRefCnt = 0;
        }
    }

    std::list<wld::fld::item::Item*> items = GetItemList();
    for (wld::fld::item::Item* item : items) {
        if (item != nullptr && IsHouseVisible(item) && item->m_HouseId == houseId.c_str()) {
            item->setHouseOut();
            item->m_HouseDoorRefCnt = 0;
        }
    }

    for (wld::fld::col::Manager::Entry& entry : wld::fld::col::g_Manager->m_Entries) {
        if (entry.m_Shape != nullptr && entry.m_Label == houseId.c_str()) {
            entry.m_Shape->m_Enabled = true;
        }
    }
    as::Context::current()->done();
}

// Hides the map objects that follow `root` (those of `group`, unless it is empty); a follower
// riding on something keeps its own visibility from then on.
// 0x7100aa0b00
static void HideHouseFollow(wld::fld::mobj::MobjHandle root, as::string group) {
    as::string rootName(root.get()->m_Name);
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        SKIP_UNLESS_FOLLOWER(mobj, rootName, group);
        if (mobj->isVisible()) {
            if (mobj->m_Ride != nullptr) {
                mobj->m_Ride->ignoreVisible = true;
            }
            HideByHouse(mobj);
        }
    }
    as::Context::current()->done();
}

// Takes back a hide of the map objects that follow `root`.
// 0x7100aa0e60
static void ShowHouseFollow(wld::fld::mobj::MobjHandle root, as::string group) {
    as::string rootName(root.get()->m_Name);
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        dbg::mobj::ObjectKey* dispos = mobj->m_Dispos;
        if (dispos == nullptr || dispos->followName == nullptr) {
            continue;
        }
        if (rootName != dispos->followName) {
            continue;
        }
        if (!group.empty() && as::string(dispos->disposId).find(group) == as::string::npos) {
            continue;
        }
        s32 count = mobj->m_HouseDoorRefCnt--;
        if (count - 1 == 0 || count < 1) {
            mobj->setHouseOut();
            mobj->m_HouseDoorRefCnt = 0;
            if (mobj->m_Ride != nullptr) {
                mobj->m_Ride->ignoreVisible = false;
            }
        }
    }
    as::Context::current()->done();
}

// The lambda numbers: lightSetting's comes first in main, so the function is defined before the others.
namespace {

// 0x7100aa24d0
void lightSetting(const as::string& houseId, const as::string& lightName, f32 intensity) {
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (mobj->m_HouseId != houseId.c_str()) {
            continue;
        }
        if (gfx::models::DefaultObj* model = GetCurrentObj(mobj)) {
            std::string name = lightName.c_str();
            // 0x7100aa2a68: the lambda
            model->forEachLight([name, intensity](const std::string& light, gfx::LightInfo& info) {
                if (light == name || name == "") {
                    info.m_IntensitySubMul = intensity;
                }
            });
        }
    }
}

}  // namespace

// Plays the light animation `light_anm_name` (or its variant with the dispos's own suffix, when
// the light file has one) on every map object of the house `houseId`, at full intensity; a model
// whose file has neither takes `intensity` instead.
// 0x7100aa11b0
static void SetLightAnimAndIntensitySubMulAll(const as::string& houseId, const as::string& light_anm_name, f32 intensity) {
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (mobj->m_HouseId != houseId.c_str()) {
            continue;
        }
        gfx::models::DefaultObj* model = GetCurrentObj(mobj);
        if (model == nullptr) {
            continue;
        }
        std::string anim = light_anm_name.c_str();
        gfx::LightAnimSet* lights = model->m_LightAnim;
        if (lights != nullptr) {
            bool hasOwn;
            {
                // "<anim>_<n>" for the dispos "..._<n>", when the file has it.
                std::string disposId = mobj->m_Dispos->disposId;
                std::string own = anim;
                size_t underscore = disposId.rfind("_");
                std::string suffix = disposId.substr(underscore, disposId.size() - underscore);
                own.append(suffix);
                hasOwn = lights->hasAnim(own.c_str());
                if (hasOwn) {
                    anim = own;
                }
            }
            bool found = hasOwn || lights->hasAnim(anim.c_str());
            std::string current = lights->getAnimName(0);
            bool playing = lights->m_Anims[0].m_IsPlaying;
            bool end = lights->m_Anims[0].m_IsEnd;
            if (found) {
                // Already playing and not over: left as it is.
                if (anim == current && playing && !end) {
                    continue;
                }
                if (model->m_LightAnim->play(anim.c_str(), 0)) {
                    // 0x7100aa23ac: the lambda
                    model->forEachLight(
                        [](const std::string& light, gfx::LightInfo& info) { info.m_IntensitySubMul = 1.0f; });
                    model->updateLightAnim();
                }
                continue;
            }
        }
        // 0x7100aa2498: the lambda
        model->forEachLight([intensity](const std::string& light, gfx::LightInfo& info) {
            info.m_IntensitySubMul = intensity;
        });
    }
    as::Context::current()->done();
}

// Sets how bright a light of a house is.
static void SetLightIntensitySubMul(const as::string& houseId, const as::string& light_name, f32 intensity) {
    lightSetting(houseId, light_name, intensity);
    as::Context::current()->done();
}

// Sets how bright all lights of a house are.
static void SetLightIntensitySubMulAll(const as::string& houseId, f32 intensity) {
    lightSetting(houseId, as::string(""), intensity);
    as::Context::current()->done();
}

// 0x7100aa26a0: every store branches on mask (a plain `= mask` keeps one zext at entry and
// moves the handle-table load into each loop).
void SetMaskFromGfxFilterAllDispos(const as::string& houseId, bool mask) {
    std::list<wld::fld::mobj::Mobj*> mobjs = GetMobjList();
    for (wld::fld::mobj::Mobj* mobj : mobjs) {
        if (mobj->m_HouseId == houseId.c_str()) {
            if (gfx::models::DefaultObj* model = GetCurrentObj(mobj)) {
                if (mask) {
                    model->m_MaskFromGfxFilter = true;
                } else {
                    model->m_MaskFromGfxFilter = false;
                }
            }
        }
    }

    std::list<wld::fld::npc::Npc*> npcs = wld::fld::g_Manager->m_NpcManager->getNpcList();
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc->m_HouseId == houseId.c_str()) {
            if (gfx::models::DefaultObj* model = GetCurrentObj(npc)) {
                if (mask) {
                    model->m_MaskFromGfxFilter = true;
                } else {
                    model->m_MaskFromGfxFilter = false;
                }
            }
        }
    }

    std::list<wld::fld::item::Item*> items = GetItemList();
    for (wld::fld::item::Item* item : items) {
        // A shop's wares are masked wherever they stand.
        if (mask && (as::string(item->m_Name).find(as::string("shp")) != as::string::npos ||
                     as::string(item->m_Name).find(as::string("bdg")) != as::string::npos)) {
            if (gfx::models::DefaultObj* model = GetCurrentObj(item)) {
                model->m_MaskFromGfxFilter = true;
            }
            continue;
        }
        if (item->m_HouseId == houseId.c_str()) {
            if (gfx::models::DefaultObj* model = GetCurrentObj(item)) {
                if (mask) {
                    model->m_MaskFromGfxFilter = true;
                } else {
                    model->m_MaskFromGfxFilter = false;
                }
            }
        }
    }
}


static as::RegisterObjectType s_Type_HouseDoorData("housedoor", "HouseDoorData", 0x0, 0x40001);
static as::RegisterObjectBehaviour s_HouseDoorData_FindHouseDoorData("housedoor", "HouseDoorData", asFUNCTION(FindHouseDoorData), "HouseDoorData@ f(string house_id)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectProperty s_HouseDoorData_open_is_bg_fast_fade("housedoor", "HouseDoorData", "bool open_is_bg_fast_fade", 0x8);
static as::RegisterObjectProperty s_HouseDoorData_open_bg_fade_play("housedoor", "HouseDoorData", "int open_bg_fade_play", 0xc);
static as::RegisterObjectProperty s_HouseDoorData_open_bg_alpha_play("housedoor", "HouseDoorData", "int open_bg_alpha_play", 0x10);
static as::RegisterObjectProperty s_HouseDoorData_open_subparam_wait("housedoor", "HouseDoorData", "int open_subparam_wait", 0x14);
static as::RegisterObjectProperty s_HouseDoorData_open_subparam_play("housedoor", "HouseDoorData", "int open_subparam_play", 0x18);
static as::RegisterObjectProperty s_HouseDoorData_open_pointlight_wait("housedoor", "HouseDoorData", "int open_pointlight_wait", 0x1c);
static as::RegisterObjectProperty s_HouseDoorData_open_pointlight_play("housedoor", "HouseDoorData", "int open_pointlight_play", 0x20);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_wait("housedoor", "HouseDoorData", "int open_mm1step_wait", 0x24);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_play("housedoor", "HouseDoorData", "int open_mm1step_play", 0x28);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_fade("housedoor", "HouseDoorData", "float open_mm1step_fade", 0x2c);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_wait("housedoor", "HouseDoorData", "int open_mm2step_wait", 0x30);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_play("housedoor", "HouseDoorData", "int open_mm2step_play", 0x34);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_fade("housedoor", "HouseDoorData", "float open_mm2step_fade", 0x38);
static as::RegisterObjectProperty s_HouseDoorData_open_ibl_wait("housedoor", "HouseDoorData", "int open_ibl_wait", 0x3c);
static as::RegisterObjectProperty s_HouseDoorData_close_subparam_wait("housedoor", "HouseDoorData", "int close_subparam_wait", 0x40);
static as::RegisterObjectProperty s_HouseDoorData_close_subbparam_play("housedoor", "HouseDoorData", "int close_subbparam_play", 0x44);
static as::RegisterObjectProperty s_HouseDoorData_close_pointlight_wait("housedoor", "HouseDoorData", "int close_pointlight_wait", 0x48);
static as::RegisterObjectProperty s_HouseDoorData_close_pointlight_play("housedoor", "HouseDoorData", "int close_pointlight_play", 0x4c);
static as::RegisterObjectProperty s_HouseDoorData_close_mm_wait("housedoor", "HouseDoorData", "int close_mm_wait", 0x50);
static as::RegisterObjectProperty s_HouseDoorData_close_mm_play("housedoor", "HouseDoorData", "int close_mm_play", 0x54);
static as::RegisterObjectProperty s_HouseDoorData_close_ibl_wait("housedoor", "HouseDoorData", "int close_ibl_wait", 0x58);
static as::RegisterGlobalFunction s_MaskFromGfxFilterAllDispos("housedoor", asFUNCTION(MaskFromGfxFilterAllDispos), "void MaskFromGfxFilterAllDispos(const string& houseId)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilterAllDispos("housedoor", asFUNCTION(UnmaskFromGfxFilterAllDispos), "void UnmaskFromGfxFilterAllDispos(const string& houseId)");
static as::RegisterGlobalFunction s_MaskFromGfxFilterHouseFollow("housedoor", asFUNCTION(MaskFromGfxFilterHouseFollow), "void MaskFromGfxFilterHouseFollow(mobj::Handle root, const string& group)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilterHouseFollow("housedoor", asFUNCTION(UnmaskFromGfxFilterHouseFollow), "void UnmaskFromGfxFilterHouseFollow(mobj::Handle root, const string& group)");
static as::RegisterGlobalFunction s_HideHouseExcept("housedoor", asFUNCTION(HideHouseExcept), "void HideHouseExcept(const string& houseId, mobj::Handle house)");
static as::RegisterGlobalFunction s_HideHouseOnly("housedoor", asFUNCTION(HideHouseOnly), "void HideHouseOnly(const string& houseId, mobj::Handle house)");
static as::RegisterGlobalFunction s_ShowHouseExcept("housedoor", asFUNCTION(ShowHouseExcept), "void ShowHouseExcept(const string& houseId, bool gobj_show)");
static as::RegisterGlobalFunction s_ShowHouseOnly("housedoor", asFUNCTION(ShowHouseOnly), "void ShowHouseOnly(const string& houseId)");
static as::RegisterGlobalFunction s_HideHouseFollow("housedoor", asFUNCTION(HideHouseFollow), "void HideHouseFollow(mobj::Handle root, string group)");
static as::RegisterGlobalFunction s_ShowHouseFollow("housedoor", asFUNCTION(ShowHouseFollow), "void ShowHouseFollow(mobj::Handle root, string group)");
static as::RegisterGlobalFunction s_SetLightAnimAndIntensitySubMulAll("housedoor", asFUNCTION(SetLightAnimAndIntensitySubMulAll), "void SetLightAnimAndIntensitySubMulAll(const string& houseId, const string& light_anm_name, float intensity )");
static as::RegisterGlobalFunction s_SetLightIntensitySubMul("housedoor", asFUNCTION(SetLightIntensitySubMul), "void SetLightIntensitySubMul(const string& houseId, const string& light_name, float intensity)");
static as::RegisterGlobalFunction s_SetLightIntensitySubMulAll("housedoor", asFUNCTION(SetLightIntensitySubMulAll), "void SetLightIntensitySubMulAll(const string& houseId, float intensity)");
