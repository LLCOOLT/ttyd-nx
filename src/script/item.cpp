// The script namespace `item`: field items (entry, drops, the pouch, item data and get events).

#include <cstring>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "dbg/mobj_key.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/mobj.h"

using wld::fld::item::Item;
using wld::fld::item::ItemHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// Script constants (registered by address).
static const s32 ITEM_FLG_WALL_CHECK = 1;
static const s32 ITEM_FLG_FIX_DROP_POS = 2;
static const s32 ITEM_FLG_FALL_RANDOM = 4;
static const s32 ITEM_FLG_ADD_POUCH = 8;
static const s32 ITEM_FLG_DISP_UI = 16;
static const s32 ITEM_FLG_EFFECT = 32;
static const s32 ITEM_FLG_NO_GET = 64;
static const s32 ITEM_FLG_SET_HIRAHIRA = 128;
static const s32 ITEM_FLG_NO_GET_COUNTER_ZERO = 256;
static const s32 ITEM_FLG_GET_SEQUENCE = 512;
static const s32 ITEM_FLG_SEAL_NO_BACK = 1024;
static const s32 ITEM_FLG_NO_SYSTEM_FLAG = 2048;
static const s32 ITEM_FLG_EFF_HIDE = 4096;
static const s32 ITEM_FLG_NO_RELATE_EFFECT = 8192;
static const s32 ITEM_FLG_DYNAMIC = 16384;
static const s32 ITEM_FLG_EFFECT_POST_UPDATE = 32768;
static const s32 ITEM_FLG_NO_AUTO_COLLECT = 131072;
static const s32 ITEM_FLG_FORCE_TOUCH_GET = 262144;
static const s32 FromType_Default = 0;
static const s32 FromType_Stay = 1;
static const s32 FromType_Enemy = 3;
static const s32 VanishType_none = 0;
static const s32 VanishType_time = 1;
static const s32 EntryType_Normal = 0;
static const s32 EntryType_Drop = 1;
static const s32 ITEM_KIND_NONE = 0;
static const s32 ITEM_KIND_KEY_NORMAL = 1;
static const s32 ITEM_KIND_KEY_KEY = 2;
static const s32 ITEM_KIND_KEY_STAGE = 3;
static const s32 ITEM_KIND_KEY_STARSTONE = 4;
static const s32 ITEM_KIND_USE_NORMAL = 5;
static const s32 ITEM_KIND_USE_ATTACK = 6;
static const s32 ITEM_KIND_USE_DEFENCE = 7;
static const s32 ITEM_KIND_USE_SUPPORT = 8;
static const s32 ITEM_KIND_USE_RECOVERY = 9;
static const s32 ITEM_KIND_USE_OTHER = 10;
static const s32 ITEM_KIND_USE_COOK = 11;
static const s32 ITEM_KIND_TRASH = 12;
static const s32 ITEM_KIND_BADGE_JUMP = 13;
static const s32 ITEM_KIND_BADGE_HAMMER = 14;
static const s32 ITEM_KIND_BADGE_COMMAND = 15;
static const s32 ITEM_KIND_BADGE_PARAM = 16;
static const s32 ITEM_KIND_BADGE_STATUS = 17;
static const s32 ITEM_KIND_BADGE_OTHER = 18;
static const s32 ITEM_KIND_IMMEDIATELY = 19;
// Not registered: the kind of the items that are only an icon (item::GetItemType).
static const s32 ITEM_KIND_ICON = 20;
static const s32 ItemType_None = 0;
static const s32 ItemType_Immediately = 1;
static const s32 ItemType_Icon = 2;
static const s32 ItemType_Pouch = 3;
static const s32 ItemType_KeyItem = 4;
static const s32 ItemType_Badge = 5;
static const s32 ItemType_Trash = 6;
static const s32 ITEM_DELETE_SOFT = 0;
static const s32 ITEM_DELETE_DIRECT = 1;

// The ItemType_* of an item of kind ITEM_KIND_*.
static s32 KindToType(s32 kind) {
    switch (kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        return ItemType_KeyItem;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        return ItemType_Pouch;
    case ITEM_KIND_TRASH:
        return ItemType_Trash;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        return ItemType_Badge;
    case ITEM_KIND_IMMEDIATELY:
        return ItemType_Immediately;
    case ITEM_KIND_ICON:
        return ItemType_Icon;
    default:
        return ItemType_None;
    }
}

// The item data at `index` of the item table, or null when the table is not loaded.
static const wld::fld::item::ItemData* GetDataByIndex(s32 index) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table != nullptr ? &table[index] : nullptr;
}

static void Undisplay(ItemHandle handle) {
    handle->m_ItemFlags &= ~wld::fld::item::ITEM_FLAG_DISPLAY;
    as::Context::current()->done();
}

static bool isDisplay(ItemHandle handle) {
    as::Context::current()->done();
    return (handle->m_ItemFlags & wld::fld::item::ITEM_FLAG_DISPLAY) != 0;
}

static void SetVanishMsec(ItemHandle handle, f32 msec) {
    handle->m_VanishFrames = msec * 30.0f / 1000.0f;
    as::Context::current()->done();
}

static void DisableVanish(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_VanishState = 0;
    item->m_VanishActive = false;
    item->m_VanishFlag = 0;
    item->m_VanishTimer = {};
    item->m_Blink = {};
    item->m_BlinkTimer = {};
    as::Context::current()->done();
}

static bool IsGetItem(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_GetItem;
}

static void SetItemFlgs(ItemHandle handle, u32 flgs, bool set) {
    Item* item = handle.operator->();
    item->m_ItemFlags = !set ? item->m_ItemFlags & ~flgs : item->m_ItemFlags | flgs;
    as::Context::current()->done();
}

static void SetVanishCountFlag(bool flag) {
    wld::fld::item::Manager* manager = wld::fld::item::g_Manager;
    manager->m_VanishCount = flag;
    as::Context::current()->done();
}

static void DeleteAllDropItem() {
    auto& list = wld::fld::item::g_Manager->m_ChrList;
    for (auto it = list.begin(); it != list.end(); ++it) {
        Item* item = static_cast<Item*>(&*it);
        if (item->m_Dispos == nullptr) {
            item->m_StatusFlags |= 0x20000000;
        }
    }
    as::Context::current()->done();
}

static void DisableDropItem() {
    wld::fld::item::g_Manager->m_DropDisabled = true;
    as::Context::current()->done();
}

static void EnableDropItem() {
    wld::fld::item::g_Manager->m_DropDisabled = false;
    as::Context::current()->done();
}

static void DisableCommonEvent(bool disable) {
    wld::fld::item::Manager* manager = wld::fld::item::g_Manager;
    manager->m_CommonEventDisabled = disable;
    as::Context::current()->done();
}

static void SetItemMax(s32 drop_item_num, s32 dispos_item_num) {
    wld::fld::item::Manager* manager = wld::fld::item::g_Manager;
    manager->m_DropItemMax = drop_item_num;
    manager->m_DisposItemMax = dispos_item_num;
    as::Context::current()->done();
}

static s32 GetPrice(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? data->price : -1;
}

static s32 GetMontePrice(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? (data->price * 2 + 2) / 3 : -1;
}

static s32 GetNeedBP(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? data->needBp : 0;
}

static as::string GetLabelName(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data != nullptr ? data->labelName : nullptr);
}

static void SetCheckWaitFall(ItemHandle handle) {
    handle->m_CheckWaitFall = true;
    as::Context::current()->done();
}

static bool IsStatField(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data->statField;
}

static void GetItemManual(ItemHandle handle) {
    handle->getItemManual();
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN ItemHandle Entry(const as::string&, const as::string&, const math::Vec3&);
HIDDEN ItemHandle EntryGallery(const as::string&, const as::string&, const math::Vec3&);
HIDDEN ItemHandle EntryForEvent(const as::string&, const as::string&, const math::Vec3&);
HIDDEN ItemHandle EntryDrop(const as::string&, const as::string&, const math::Vec3&);
HIDDEN ItemHandle EntryDropDiscard(const as::string&, const as::string&, const math::Vec3&);
HIDDEN ItemHandle EntryDropForMobj(const as::string&, const as::string&, const math::Vec3&, wld::fld::mobj::MobjHandle);
HIDDEN ItemHandle EntryDropRecycle(ItemHandle, const math::Vec3&);
HIDDEN void WaitIsReady(ItemHandle);
HIDDEN void Display(ItemHandle);
static s32 GetNumDispos(const as::string& name) {
    as::Context::current()->done();
    return 0;
}
static as::string GetNameDispos(s32 index, const as::string& name) {
    as::string none("");
    return as::string(none);
}
HIDDEN ItemHandle GetHandleDispos(s32, const as::string&);
HIDDEN void Delete(ItemHandle, s32);
static void EnableVanish(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_VanishState = 1;
    item->m_VanishActive = true;
    item->m_VanishFlag = 1;
    item->m_VanishTimer.elapsed = 0;
    item->m_VanishTimer.limit = item->m_VanishFrames > 0.0f ? item->m_VanishFrames : 340.0f;
    item->m_Blink.start = 150;
    item->m_Blink.interval = 2;
    item->m_BlinkTimer = {};
    item->m_HouseOut = true;
    as::Context::current()->done();
}
static void PlayGetEffect(ItemHandle handle, bool use_effect, bool use_se) {
    handle->playGetEffect(use_effect, use_se);
    as::Context::current()->done();
}
HIDDEN void Stop(ItemHandle);
// The item lot `name`, or null.
static const wld::fld::item::ItemLotData* FindItemLot(const char* name) {
    const wld::fld::item::ItemLotData* lot = static_cast<const wld::fld::item::ItemLotData*>(
        g_Wld->m_FldData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    if (lot != nullptr) {
        for (; lot->name != nullptr; lot++) {
            if (std::strcmp(lot->name, name) == 0) {
                return lot;
            }
        }
    }
    return nullptr;
}
static s32 GetItemLotCount(const as::string& name) {
    as::Context::current()->done();
    const wld::fld::item::ItemLotData* lot = FindItemLot(name.c_str());
    return lot != nullptr ? lot->count : 0;
}
HIDDEN bool GetItemTable(const as::string&, s32, as::string&, f32&);
HIDDEN bool IsItemSetOnceItem(const as::string&);
HIDDEN bool CheckPouch(const as::string&);
HIDDEN bool CheckPouch(ItemHandle);
HIDDEN bool TryAddPouch(ItemHandle, bool);
HIDDEN bool TryAddPouch(const as::string&, bool);
static bool RemovePouch(const as::string& item_id) {
    as::Context::current()->done();
    const char* id = item_id.c_str();
    bool removed = pouch::g_PouchData->removeItem(id);
    if (removed) {
        pouch::g_PouchData->reviseMarioParam();
        pouch::g_PouchData->revisePartyParam();
    }
    return removed;
}
static bool IsStatKeyItem(ItemHandle handle) {
    as::Context::current()->done();
    s32 kind = handle->m_Data->kind;
    return kind >= ITEM_KIND_KEY_NORMAL && kind <= ITEM_KIND_KEY_STARSTONE;
}
static bool IsStatField(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->statField;
}
static bool IsStatBattle(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->statBattle;
}
HIDDEN void UsePouchItem(ItemHandle, const as::string&);
static bool IsCollected(const as::string& item_id) {
    as::Context::current()->done();
    std::string flag = wld::fld::item::GetCollectedFlag(item_id);
    return pouch::g_Switch->getGswf(flag.c_str());
}
static void Collected(const as::string& item_id) {
    as::Context::current()->done();
    wld::fld::item::SetCollected(item_id);
}
static void SetUseEvent(const as::string& item_id, const as::string& func_name) {
    as::Context::current()->done();
    wld::fld::item::Manager* manager = wld::fld::item::g_Manager;
    for (s32 i = 0; i < 2; i++) {
        if (manager->m_UseEvents[i].itemId.empty()) {
            manager->m_UseEvents[i].itemId = item_id;
            manager->m_UseEvents[i].funcName = func_name;
            return;
        }
    }
}
static void SetUseEvent(const as::string& item_id) {
    as::Context::current()->done();
    wld::fld::item::g_Manager->setUseEvent(item_id);
}
HIDDEN void GotoEntryState(ItemHandle, f32, f32);
// The bit of Chr::m_StatusFlags an item keeps while its no-get counter runs.
static const u32 ITEM_STATUS_NO_GET = 0x10000;
static void GotoWaitState(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_StateManager->change(wld::fld::item::ITEM_STATE_WAIT);
    item->m_StatusFlags &= ~ITEM_STATUS_NO_GET;
    as::Context::current()->done();
}
static void GotoFallState(ItemHandle handle, bool) {
    handle->m_StateManager->change(wld::fld::item::ITEM_STATE_FALL);
    as::Context::current()->done();
}
static void GotoEscapeState(ItemHandle handle) {
    handle->m_StateManager->change(wld::fld::item::ITEM_STATE_ESCAPE_BOUND);
    as::Context::current()->done();
}
static void SetNoGetCounter(ItemHandle handle, s32 count) {
    Item* item = handle.get();
    bool zero = (item->m_ItemFlags & ITEM_FLG_NO_GET_COUNTER_ZERO) != 0;
    if (count < 0) {
        count = zero ? 0 : 30;
    } else if (zero) {
        count = 0;
    }
    if (count != 0) {
        item->m_StatusFlags |= ITEM_STATUS_NO_GET;
    } else {
        item->m_StatusFlags &= ~ITEM_STATUS_NO_GET;
    }
    item->m_NoGetCounter = count;
    as::Context::current()->done();
}
HIDDEN void GetFieldItem(ItemHandle);
HIDDEN void WaitEvent(ItemHandle);
static bool IsWait(ItemHandle handle) {
    as::Context::current()->done();
    wld::base::State<Item>* state = handle->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == wld::fld::item::ITEM_STATE_WAIT;
}
static bool IsEntryState(ItemHandle handle) {
    as::Context::current()->done();
    wld::base::State<Item>* state = handle->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == wld::fld::item::ITEM_STATE_ENTRY;
}
static void SetItemGetFlag(ItemHandle handle, bool set) {
    Item* item = handle.get();
    if (!item->m_GetFlag.empty()) {
        pouch::g_Switch->setGswf(item->m_GetFlag.c_str(), set);
    }
    as::Context::current()->done();
}
HIDDEN void ResetFlagAll(const as::string&);
static as::string GetContentsLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->contentsLabel);
}
static as::string GetLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->labelName);
}
static as::string GetMonosiriLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->monosiriLabel);
}
static as::string GetItemGetEvent(ItemHandle handle) {
    as::Context::current()->done();
    return as::string(handle->m_GetEventName.c_str());
}
static void SetItemGetEvent(ItemHandle handle, const as::string& func_name) {
    Item* item = handle.get();
    const char* name = func_name.c_str();
    item->m_GetEventName = name != nullptr ? name : "";
    if (name != nullptr) {
        item->m_GetEventType = 1;
    }
    as::Context::current()->done();
}
static void SetItemGetFunc(ItemHandle handle, const as::string& func_name) {
    Item* item = handle.get();
    const char* name = func_name.c_str();
    item->m_GetFunc = name != nullptr ? name : "";
    as::Context::current()->done();
}
static void SetBoundSE(ItemHandle handle, const as::string& label) {
    Item* item = handle.get();
    if (const char* name = label.c_str()) {
        item->m_BoundSE = name;
    }
    as::Context::current()->done();
}
HIDDEN void SetStayEffect(ItemHandle, const as::string&);
static void SetGettableEffect(ItemHandle handle, const as::string& label) {
    Item* item = handle.get();
    if (const char* name = label.c_str()) {
        item->m_GettableEffect = name;
    } else {
        item->m_GettableEffect = "";
    }
    as::Context::current()->done();
}
static s32 GetPrice(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return data != nullptr ? data->price : -1;
}
static as::string GetLabelName(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return as::string(data != nullptr ? data->labelName : nullptr);
}
static as::string GetId(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return as::string(data != nullptr ? data->id : nullptr);
}
static s32 GetItemKind(as::string item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 kind = data != nullptr ? data->kind : ITEM_KIND_NONE;
    as::Context::current()->done();
    return kind;
}
static s32 GetItemType(as::string item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 type = data != nullptr ? KindToType(data->kind) : ItemType_None;
    as::Context::current()->done();
    return type;
}
HIDDEN as::string GetItemIconId(as::string);
static bool IsExistDropItem() {
    as::Context::current()->done();
    auto& list = wld::fld::item::g_Manager->m_ChrList;
    for (auto it = list.begin(); it != list.end(); ++it) {
        Item* item = static_cast<Item*>(&*it);
        if (item->m_Dispos == nullptr) {
            return true;
        }
    }
    return false;
}
static void RunGetFuncForMobj(ItemHandle handle) {
    handle->runGetFuncForMobj();
    as::Context::current()->done();
}
static void CollectForDispos(ItemHandle handle) {
    if (const void* dispos = handle->m_Dispos) {
        dbg::mobj::g_CollectedManager->collect(static_cast<const dbg::mobj::CollectKey*>(dispos));
    }
    as::Context::current()->done();
}
static bool IsFirstInvisible(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstInvisible;
}
static bool IsDisposFirstInvisible(ItemHandle handle) {
    as::Context::current()->done();
    const dbg::mobj::CollectKey* dispos = static_cast<const dbg::mobj::CollectKey*>(handle->m_Dispos);
    return dispos != nullptr && dispos->firstInvisible;
}

static as::RegisterGlobalProperty s_ITEM_FLG_WALL_CHECK("item", "const as_s32 ITEM_FLG_WALL_CHECK", &ITEM_FLG_WALL_CHECK);
static as::RegisterGlobalProperty s_ITEM_FLG_FIX_DROP_POS("item", "const as_s32 ITEM_FLG_FIX_DROP_POS", &ITEM_FLG_FIX_DROP_POS);
static as::RegisterGlobalProperty s_ITEM_FLG_FALL_RANDOM("item", "const as_s32 ITEM_FLG_FALL_RANDOM", &ITEM_FLG_FALL_RANDOM);
static as::RegisterGlobalProperty s_ITEM_FLG_ADD_POUCH("item", "const as_s32 ITEM_FLG_ADD_POUCH", &ITEM_FLG_ADD_POUCH);
static as::RegisterGlobalProperty s_ITEM_FLG_DISP_UI("item", "const as_s32 ITEM_FLG_DISP_UI", &ITEM_FLG_DISP_UI);
static as::RegisterGlobalProperty s_ITEM_FLG_EFFECT("item", "const as_s32 ITEM_FLG_EFFECT", &ITEM_FLG_EFFECT);
static as::RegisterGlobalProperty s_ITEM_FLG_NO_GET("item", "const as_s32 ITEM_FLG_NO_GET", &ITEM_FLG_NO_GET);
static as::RegisterGlobalProperty s_ITEM_FLG_SET_HIRAHIRA("item", "const as_s32 ITEM_FLG_SET_HIRAHIRA", &ITEM_FLG_SET_HIRAHIRA);
static as::RegisterGlobalProperty s_ITEM_FLG_NO_GET_COUNTER_ZERO("item", "const as_s32 ITEM_FLG_NO_GET_COUNTER_ZERO", &ITEM_FLG_NO_GET_COUNTER_ZERO);
static as::RegisterGlobalProperty s_ITEM_FLG_GET_SEQUENCE("item", "const as_s32 ITEM_FLG_GET_SEQUENCE", &ITEM_FLG_GET_SEQUENCE);
static as::RegisterGlobalProperty s_ITEM_FLG_SEAL_NO_BACK("item", "const as_s32 ITEM_FLG_SEAL_NO_BACK", &ITEM_FLG_SEAL_NO_BACK);
static as::RegisterGlobalProperty s_ITEM_FLG_NO_SYSTEM_FLAG("item", "const as_s32 ITEM_FLG_NO_SYSTEM_FLAG", &ITEM_FLG_NO_SYSTEM_FLAG);
static as::RegisterGlobalProperty s_ITEM_FLG_EFF_HIDE("item", "const as_s32 ITEM_FLG_EFF_HIDE", &ITEM_FLG_EFF_HIDE);
static as::RegisterGlobalProperty s_ITEM_FLG_NO_RELATE_EFFECT("item", "const as_s32 ITEM_FLG_NO_RELATE_EFFECT", &ITEM_FLG_NO_RELATE_EFFECT);
static as::RegisterGlobalProperty s_ITEM_FLG_DYNAMIC("item", "const as_s32 ITEM_FLG_DYNAMIC", &ITEM_FLG_DYNAMIC);
static as::RegisterGlobalProperty s_ITEM_FLG_EFFECT_POST_UPDATE("item", "const as_s32 ITEM_FLG_EFFECT_POST_UPDATE", &ITEM_FLG_EFFECT_POST_UPDATE);
static as::RegisterGlobalProperty s_ITEM_FLG_NO_AUTO_COLLECT("item", "const as_s32 ITEM_FLG_NO_AUTO_COLLECT", &ITEM_FLG_NO_AUTO_COLLECT);
static as::RegisterGlobalProperty s_ITEM_FLG_FORCE_TOUCH_GET("item", "const as_s32 ITEM_FLG_FORCE_TOUCH_GET", &ITEM_FLG_FORCE_TOUCH_GET);
static as::RegisterGlobalProperty s_FromType_Default("item", "const as_s32 FromType_Default", &FromType_Default);
static as::RegisterGlobalProperty s_FromType_Stay("item", "const as_s32 FromType_Stay", &FromType_Stay);
static as::RegisterGlobalProperty s_FromType_Enemy("item", "const as_s32 FromType_Enemy", &FromType_Enemy);
static as::RegisterGlobalProperty s_VanishType_none("item", "const as_s32 VanishType_none", &VanishType_none);
static as::RegisterGlobalProperty s_VanishType_time("item", "const as_s32 VanishType_time", &VanishType_time);
static as::RegisterGlobalProperty s_EntryType_Normal("item", "const as_s32 EntryType_Normal", &EntryType_Normal);
static as::RegisterGlobalProperty s_EntryType_Drop("item", "const as_s32 EntryType_Drop", &EntryType_Drop);
static as::RegisterGlobalProperty s_ITEM_KIND_NONE("item", "const as_s32 ITEM_KIND_NONE", &ITEM_KIND_NONE);
static as::RegisterGlobalProperty s_ITEM_KIND_KEY_NORMAL("item", "const as_s32 ITEM_KIND_KEY_NORMAL", &ITEM_KIND_KEY_NORMAL);
static as::RegisterGlobalProperty s_ITEM_KIND_KEY_KEY("item", "const as_s32 ITEM_KIND_KEY_KEY", &ITEM_KIND_KEY_KEY);
static as::RegisterGlobalProperty s_ITEM_KIND_KEY_STAGE("item", "const as_s32 ITEM_KIND_KEY_STAGE", &ITEM_KIND_KEY_STAGE);
static as::RegisterGlobalProperty s_ITEM_KIND_KEY_STARSTONE("item", "const as_s32 ITEM_KIND_KEY_STARSTONE", &ITEM_KIND_KEY_STARSTONE);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_NORMAL("item", "const as_s32 ITEM_KIND_USE_NORMAL", &ITEM_KIND_USE_NORMAL);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_ATTACK("item", "const as_s32 ITEM_KIND_USE_ATTACK", &ITEM_KIND_USE_ATTACK);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_DEFENCE("item", "const as_s32 ITEM_KIND_USE_DEFENCE", &ITEM_KIND_USE_DEFENCE);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_SUPPORT("item", "const as_s32 ITEM_KIND_USE_SUPPORT", &ITEM_KIND_USE_SUPPORT);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_RECOVERY("item", "const as_s32 ITEM_KIND_USE_RECOVERY", &ITEM_KIND_USE_RECOVERY);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_OTHER("item", "const as_s32 ITEM_KIND_USE_OTHER", &ITEM_KIND_USE_OTHER);
static as::RegisterGlobalProperty s_ITEM_KIND_USE_COOK("item", "const as_s32 ITEM_KIND_USE_COOK", &ITEM_KIND_USE_COOK);
static as::RegisterGlobalProperty s_ITEM_KIND_TRASH("item", "const as_s32 ITEM_KIND_TRASH", &ITEM_KIND_TRASH);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_JUMP("item", "const as_s32 ITEM_KIND_BADGE_JUMP", &ITEM_KIND_BADGE_JUMP);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_HAMMER("item", "const as_s32 ITEM_KIND_BADGE_HAMMER", &ITEM_KIND_BADGE_HAMMER);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_COMMAND("item", "const as_s32 ITEM_KIND_BADGE_COMMAND", &ITEM_KIND_BADGE_COMMAND);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_PARAM("item", "const as_s32 ITEM_KIND_BADGE_PARAM", &ITEM_KIND_BADGE_PARAM);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_STATUS("item", "const as_s32 ITEM_KIND_BADGE_STATUS", &ITEM_KIND_BADGE_STATUS);
static as::RegisterGlobalProperty s_ITEM_KIND_BADGE_OTHER("item", "const as_s32 ITEM_KIND_BADGE_OTHER", &ITEM_KIND_BADGE_OTHER);
static as::RegisterGlobalProperty s_ITEM_KIND_IMMEDIATELY("item", "const as_s32 ITEM_KIND_IMMEDIATELY", &ITEM_KIND_IMMEDIATELY);
static as::RegisterGlobalProperty s_ItemType_None("item", "const as_s32 ItemType_None", &ItemType_None);
static as::RegisterGlobalProperty s_ItemType_Immediately("item", "const as_s32 ItemType_Immediately", &ItemType_Immediately);
static as::RegisterGlobalProperty s_ItemType_Icon("item", "const as_s32 ItemType_Icon", &ItemType_Icon);
static as::RegisterGlobalProperty s_ItemType_Pouch("item", "const as_s32 ItemType_Pouch", &ItemType_Pouch);
static as::RegisterGlobalProperty s_ItemType_KeyItem("item", "const as_s32 ItemType_KeyItem", &ItemType_KeyItem);
static as::RegisterGlobalProperty s_ItemType_Badge("item", "const as_s32 ItemType_Badge", &ItemType_Badge);
static as::RegisterGlobalProperty s_ItemType_Trash("item", "const as_s32 ItemType_Trash", &ItemType_Trash);
static as::RegisterGlobalFunction s_Entry("item", asFUNCTION(Entry), "Handle Entry(const ::string& name, const ::string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_EntryGallery("item", asFUNCTION(EntryGallery), "Handle EntryGallery(const ::string& name, const ::string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_EntryForEvent("item", asFUNCTION(EntryForEvent), "Handle EntryForEvent(const ::string& name, const ::string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_EntryDrop("item", asFUNCTION(EntryDrop), "Handle EntryDrop(const ::string& name, const ::string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_EntryDropDiscard("item", asFUNCTION(EntryDropDiscard), "Handle EntryDropDiscard(const ::string& name, const ::string& id, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_EntryDropForMobj("item", asFUNCTION(EntryDropForMobj), "Handle EntryDropForMobj(const ::string& name, const ::string& id, const math::Vec3& pos, mobj::Handle mobj)");
static as::RegisterGlobalFunction s_EntryDropRecycle("item", asFUNCTION(EntryDropRecycle), "Handle EntryDropRecycle(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_WaitIsReady("item", asFUNCTION(WaitIsReady), "void WaitIsReady(Handle handle)");
static as::RegisterGlobalFunction s_Display("item", asFUNCTION(Display), "void Display(Handle handle)");
static as::RegisterGlobalFunction s_Undisplay("item", asFUNCTION(Undisplay), "void Undisplay(Handle handle)");
static as::RegisterGlobalFunction s_isDisplay("item", asFUNCTION(isDisplay), "bool isDisplay(Handle handle)");
static as::RegisterGlobalFunction s_GetNumDispos("item", asFUNCTION(GetNumDispos), "int GetNumDispos(const ::string& name)");
static as::RegisterGlobalFunction s_GetNameDispos("item", asFUNCTION(GetNameDispos), "string GetNameDispos(int index, const ::string& name)");
static as::RegisterGlobalFunction s_GetHandleDispos("item", asFUNCTION(GetHandleDispos), "Handle GetHandleDispos(int index, const ::string& name)");
static as::RegisterGlobalProperty s_ITEM_DELETE_SOFT("item", "const as_s32 ITEM_DELETE_SOFT", &ITEM_DELETE_SOFT);
static as::RegisterGlobalProperty s_ITEM_DELETE_DIRECT("item", "const as_s32 ITEM_DELETE_DIRECT", &ITEM_DELETE_DIRECT);
static as::RegisterGlobalFunction s_Delete("item", asFUNCTION(Delete), "void Delete(Handle handle, int type)");
static as::RegisterGlobalFunction s_SetVanishMsec("item", asFUNCTION(SetVanishMsec), "void SetVanishMsec(Handle handle, f32 msec)");
static as::RegisterGlobalFunction s_EnableVanish("item", asFUNCTION(EnableVanish), "void EnableVanish(Handle handle)");
static as::RegisterGlobalFunction s_DisableVanish("item", asFUNCTION(DisableVanish), "void DisableVanish(Handle handle)");
static as::RegisterGlobalFunction s_PlayGetEffect("item", asFUNCTION(PlayGetEffect), "void PlayGetEffect(Handle handle, bool use_effect = true, bool use_se = false)");
static as::RegisterGlobalFunction s_Stop("item", asFUNCTION(Stop), "void Stop(Handle handle)");
static as::RegisterGlobalFunction s_GetItemLotCount("item", asFUNCTION(GetItemLotCount), "int GetItemLotCount(const ::string& set)");
static as::RegisterGlobalFunction s_GetItemTable("item", asFUNCTION(GetItemTable), "bool GetItemTable(const ::string& set, int no, ::string& id, float& count)");
static as::RegisterGlobalFunction s_IsItemSetOnceItem("item", asFUNCTION(IsItemSetOnceItem), "bool IsItemSetOnceItem(const ::string& set)");
static as::RegisterGlobalFunction s_CheckPouch("item", asFUNCTIONPR(CheckPouch, (const as::string&), bool), "bool CheckPouch(const string& item_id)");
static as::RegisterGlobalFunction s_CheckPouch2("item", asFUNCTIONPR(CheckPouch, (ItemHandle), bool), "bool CheckPouch(Handle handle)");
static as::RegisterGlobalFunction s_IsGetItem("item", asFUNCTION(IsGetItem), "bool IsGetItem(Handle handle)");
static as::RegisterGlobalFunction s_TryAddPouch("item", asFUNCTIONPR(TryAddPouch, (ItemHandle, bool), bool), "bool TryAddPouch(Handle handle, bool get_quick = false)");
static as::RegisterGlobalFunction s_TryAddPouch2("item", asFUNCTIONPR(TryAddPouch, (const as::string&, bool), bool), "bool TryAddPouch(const string& id, bool get_quick = false)");
static as::RegisterGlobalFunction s_RemovePouch("item", asFUNCTION(RemovePouch), "bool RemovePouch(const string& item_id)");
static as::RegisterGlobalFunction s_IsStatKeyItem("item", asFUNCTION(IsStatKeyItem), "bool IsStatKeyItem(Handle handle)");
static as::RegisterGlobalFunction s_IsStatField("item", asFUNCTIONPR(IsStatField, (ItemHandle), bool), "bool IsStatField(Handle handle)");
static as::RegisterGlobalFunction s_IsStatField2("item", asFUNCTIONPR(IsStatField, (const as::string&), bool), "bool IsStatField(const string& item_id)");
static as::RegisterGlobalFunction s_IsStatBattle("item", asFUNCTION(IsStatBattle), "bool IsStatBattle(Handle handle)");
static as::RegisterGlobalFunction s_UsePouchItem("item", asFUNCTION(UsePouchItem), "void UsePouchItem(Handle handle, const ::string& item_id)");
static as::RegisterGlobalFunction s_IsCollected("item", asFUNCTION(IsCollected), "bool IsCollected(const string& item_id)");
static as::RegisterGlobalFunction s_Collected("item", asFUNCTION(Collected), "void Collected(const string& item_id)");
static as::RegisterGlobalFunction s_SetUseEvent("item", asFUNCTIONPR(SetUseEvent, (const as::string&, const as::string&), void), "void SetUseEvent(const ::string& item_id, const ::string& func_name)");
static as::RegisterGlobalFunction s_SetUseEvent2("item", asFUNCTIONPR(SetUseEvent, (const as::string&), void), "void SetUseEvent(const ::string& item_id)");
static as::RegisterGlobalFunction s_GotoEntryState("item", asFUNCTION(GotoEntryState), "void GotoEntryState(Handle handle, f32 dir, f32 speed)");
static as::RegisterGlobalFunction s_GotoWaitState("item", asFUNCTION(GotoWaitState), "void GotoWaitState(Handle handle)");
static as::RegisterGlobalFunction s_GotoFallState("item", asFUNCTION(GotoFallState), "void GotoFallState(Handle handle, bool rand = false)");
static as::RegisterGlobalFunction s_GotoEscapeState("item", asFUNCTION(GotoEscapeState), "void GotoEscapeState(Handle handle)");
static as::RegisterGlobalFunction s_SetNoGetCounter("item", asFUNCTION(SetNoGetCounter), "void SetNoGetCounter(Handle handle, int count=-1)");
static as::RegisterGlobalFunction s_GetItemManual("item", asFUNCTION(GetItemManual), "void GetItemManual(Handle handle)");
static as::RegisterGlobalFunction s_GetFieldItem("item", asFUNCTION(GetFieldItem), "void GetFieldItem(Handle handle)");
static as::RegisterGlobalFunction s_WaitEvent("item", asFUNCTION(WaitEvent), "void WaitEvent(Handle handle)");
static as::RegisterGlobalFunction s_IsWait("item", asFUNCTION(IsWait), "bool IsWait(Handle handle)");
static as::RegisterGlobalFunction s_IsEntryState("item", asFUNCTION(IsEntryState), "bool IsEntryState(Handle handle)");
static as::RegisterGlobalFunction s_SetItemFlgs("item", asFUNCTION(SetItemFlgs), "void SetItemFlgs(Handle handle, u32 flgs, bool set)");
static as::RegisterGlobalFunction s_SetItemGetFlag("item", asFUNCTION(SetItemGetFlag), "void SetItemGetFlag(Handle handle, bool set)");
static as::RegisterGlobalFunction s_ResetFlagAll("item", asFUNCTION(ResetFlagAll), "void ResetFlagAll(const string& )");
static as::RegisterGlobalFunction s_GetContentsLabel("item", asFUNCTION(GetContentsLabel), "::string GetContentsLabel(const ::string& item_id)");
static as::RegisterGlobalFunction s_GetLabel("item", asFUNCTION(GetLabel), "::string GetLabel(const ::string& item_id)");
static as::RegisterGlobalFunction s_GetMonosiriLabel("item", asFUNCTION(GetMonosiriLabel), "::string GetMonosiriLabel(const ::string& item_id)");
static as::RegisterGlobalFunction s_GetItemGetEvent("item", asFUNCTION(GetItemGetEvent), "string GetItemGetEvent(Handle handle)");
static as::RegisterGlobalFunction s_SetItemGetEvent("item", asFUNCTION(SetItemGetEvent), "void SetItemGetEvent(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SetItemGetFunc("item", asFUNCTION(SetItemGetFunc), "void SetItemGetFunc(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SetBoundSE("item", asFUNCTION(SetBoundSE), "void SetBoundSE(Handle handle, const string& label)");
static as::RegisterGlobalFunction s_SetStayEffect("item", asFUNCTION(SetStayEffect), "void SetStayEffect(Handle handle, const string& label)");
static as::RegisterGlobalFunction s_SetGettableEffect("item", asFUNCTION(SetGettableEffect), "void SetGettableEffect(Handle handle, const string& label)");
static as::RegisterGlobalFunction s_SetVanishCountFlag("item", asFUNCTION(SetVanishCountFlag), "void SetVanishCountFlag(bool flag)");
static as::RegisterGlobalFunction s_DeleteAllDropItem("item", asFUNCTION(DeleteAllDropItem), "void DeleteAllDropItem()");
static as::RegisterGlobalFunction s_DisableDropItem("item", asFUNCTION(DisableDropItem), "void DisableDropItem()");
static as::RegisterGlobalFunction s_EnableDropItem("item", asFUNCTION(EnableDropItem), "void EnableDropItem()");
static as::RegisterGlobalFunction s_DisableCommonEvent("item", asFUNCTION(DisableCommonEvent), "void DisableCommonEvent(bool disable)");
static as::RegisterGlobalFunction s_SetItemMax("item", asFUNCTION(SetItemMax), "void SetItemMax(s32 drop_item_num, s32 dispos_item_num)");
static as::RegisterGlobalFunction s_GetPrice("item", asFUNCTIONPR(GetPrice, (const as::string&), s32), "int GetPrice(const string& item_id)");
static as::RegisterGlobalFunction s_GetPrice2("item", asFUNCTIONPR(GetPrice, (s32), s32), "int GetPrice(s32 itemIndex)");
static as::RegisterGlobalFunction s_GetMontePrice("item", asFUNCTION(GetMontePrice), "int GetMontePrice(const string& item_id)");
static as::RegisterGlobalFunction s_GetNeedBP("item", asFUNCTION(GetNeedBP), "int GetNeedBP(const string& item_id)");
static as::RegisterGlobalFunction s_GetLabelName("item", asFUNCTIONPR(GetLabelName, (const as::string&), as::string), "string GetLabelName(const string& item_id)");
static as::RegisterGlobalFunction s_GetLabelName2("item", asFUNCTIONPR(GetLabelName, (s32), as::string), "string GetLabelName(s32 itemIndex)");
static as::RegisterGlobalFunction s_GetId("item", asFUNCTION(GetId), "string GetId(s32 itemIndex)");
static as::RegisterGlobalFunction s_GetItemKind("item", asFUNCTION(GetItemKind), "as_s32 GetItemKind(string item_id)");
static as::RegisterGlobalFunction s_GetItemType("item", asFUNCTION(GetItemType), "as_s32 GetItemType(string item_id)");
static as::RegisterGlobalFunction s_GetItemIconId("item", asFUNCTION(GetItemIconId), "string GetItemIconId(string item_id)");
static as::RegisterGlobalFunction s_IsExistDropItem("item", asFUNCTION(IsExistDropItem), "bool IsExistDropItem()");
static as::RegisterGlobalFunction s_RunGetFuncForMobj("item", asFUNCTION(RunGetFuncForMobj), "void RunGetFuncForMobj(item::Handle handle)");
static as::RegisterGlobalFunction s_CollectForDispos("item", asFUNCTION(CollectForDispos), "void CollectForDispos(item::Handle handle)");
static as::RegisterGlobalFunction s_IsFirstInvisible("item", asFUNCTION(IsFirstInvisible), "bool IsFirstInvisible(item::Handle handle)");
static as::RegisterGlobalFunction s_IsDisposFirstInvisible("item", asFUNCTION(IsDisposFirstInvisible), "bool IsDisposFirstInvisible(item::Handle handle)");
static as::RegisterGlobalFunction s_SetCheckWaitFall("item", asFUNCTION(SetCheckWaitFall), "void SetCheckWaitFall(Handle handle)");
