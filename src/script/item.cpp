// The script namespace `item`: field items (entry, drops, the pouch, item data and get events).

#include <algorithm>
#include <cctype>
#include <cstring>
#include <random>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "dbg/mobj_key.h"
#include "eft/manager.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "sys/system.h"
#include "ui/hud/hud.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/fld/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/lot.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace item {
/**
 * Kills the item's stay effect and enters effect `name` at the origin (src/wld/fld/item/item.cpp, declared
 * here because wld/fld/item/item.h is wide).
 */
void EnterStayEffect(Item* item, const char* name);
}  // namespace item
}  // namespace fld
}  // namespace wld

using wld::fld::item::Item;
using wld::fld::item::ItemHandle;

// Constants that the scripts read.
static const s32 ITEM_FLG_WALL_CHECK = 1 << 0;
static const s32 ITEM_FLG_FIX_DROP_POS = 1 << 1;
static const s32 ITEM_FLG_FALL_RANDOM = 1 << 2;
static const s32 ITEM_FLG_ADD_POUCH = 1 << 3;
static const s32 ITEM_FLG_DISP_UI = 1 << 4;
static const s32 ITEM_FLG_EFFECT = 1 << 5;
static const s32 ITEM_FLG_NO_GET = 1 << 6;
static const s32 ITEM_FLG_SET_HIRAHIRA = 1 << 7;
static const s32 ITEM_FLG_NO_GET_COUNTER_ZERO = 1 << 8;
static const s32 ITEM_FLG_GET_SEQUENCE = 1 << 9;
static const s32 ITEM_FLG_SEAL_NO_BACK = 1 << 10;
static const s32 ITEM_FLG_NO_SYSTEM_FLAG = 1 << 11;
static const s32 ITEM_FLG_EFF_HIDE = 1 << 12;
static const s32 ITEM_FLG_NO_RELATE_EFFECT = 1 << 13;
static const s32 ITEM_FLG_DYNAMIC = 1 << 14;
static const s32 ITEM_FLG_EFFECT_POST_UPDATE = 1 << 15;
static const s32 ITEM_FLG_NO_AUTO_COLLECT = 1 << 17;
static const s32 ITEM_FLG_FORCE_TOUCH_GET = 1 << 18;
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

/** The ItemType_* of an item of kind ITEM_KIND_*. */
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

/** The item data at `index` of the item table, or null when the table is not loaded. */
static const wld::fld::item::ItemData* GetDataByIndex(s32 index) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table != nullptr ? &table[index] : nullptr;
}

/** Ends Display, so that Mario can take the item by touching it again. */
static void Undisplay(ItemHandle handle) {
    handle->m_ItemFlags &= ~wld::fld::item::ITEM_FLG_NO_GET;
    as::Context::current()->done();
}

/** Whether an item is only on display (see Display). */
static bool isDisplay(ItemHandle handle) {
    as::Context::current()->done();
    return (handle->m_ItemFlags & wld::fld::item::ITEM_FLG_NO_GET) != 0;
}

/** Sets after how many milliseconds an item vanishes. */
static void SetVanishMsec(ItemHandle handle, f32 msec) {
    handle->m_VanishFrames = msec * 30.0f / 1000.0f;
    as::Context::current()->done();
}

/** Keeps an item from vanishing after a while. */
static void DisableVanish(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_VanishType = wld::fld::item::VANISH_TYPE_NONE;
    item->m_Vanish.hideFrame = 0;
    item->m_Vanish.timer = {};
    item->m_Vanish.blink = {};
    item->m_Vanish.blinkTimer = {};
    item->m_Vanish.active = false;
    as::Context::current()->done();
}

/** Whether Mario has got an item. */
static bool IsGetItem(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_GetItem;
}

/** Sets or clears flags of an item (ITEM_FLG_*). */
static void SetItemFlgs(ItemHandle handle, u32 flgs, bool set) {
    Item* item = handle.operator->();
    item->m_ItemFlags = !set ? item->m_ItemFlags & ~flgs : item->m_ItemFlags | flgs;
    as::Context::current()->done();
}

/** Sets whether the time after which dropped items vanish runs. */
static inline void SetVanishCount(wld::fld::item::Manager* manager, bool flag) {
    manager->m_VanishCount = flag;
}

/** Lets the time run after which dropped items vanish, or stops it. Guess: from the name. */
static void SetVanishCountFlag(bool flag) {
    SetVanishCount(wld::fld::item::g_Manager, flag);
    as::Context::current()->done();
}

/** Takes away all items that were dropped, but not those that belong to the map. */
static void DeleteAllDropItem() {
    auto& list = wld::fld::item::g_Manager->m_ChrList;
    for (auto it = list.begin(); it != list.end(); ++it) {
        Item* item = static_cast<Item*>(&*it);
        if (item->m_Dispos == nullptr) {
            item->m_StatusFlags |= wld::chr::STATUS_REMOVABLE;
        }
    }
    as::Context::current()->done();
}

/** Keeps items from being dropped. */
static void DisableDropItem() {
    wld::fld::item::g_Manager->m_DropDisabled = true;
    as::Context::current()->done();
}

/** Lets items be dropped again. */
static void EnableDropItem() {
    wld::fld::item::g_Manager->m_DropDisabled = false;
    as::Context::current()->done();
}

/** Sets whether the usual scene when Mario gets an item is left out. */
static inline void SetCommonEventDisabled(wld::fld::item::Manager* manager, bool disable) {
    manager->m_CommonEventDisabled = disable;
}

/** Leaves out the usual scene when Mario gets an item, or not. Guess: from the name. */
static void DisableCommonEvent(bool disable) {
    SetCommonEventDisabled(wld::fld::item::g_Manager, disable);
    as::Context::current()->done();
}

/** Sets how many dropped items and how many items of the map there may be at a time. */
static void SetItemMax(s32 drop_item_num, s32 dispos_item_num) {
    wld::fld::item::Manager* manager = wld::fld::item::g_Manager;
    manager->m_DropItemMax = drop_item_num;
    manager->m_DisposItemMax = dispos_item_num;
    as::Context::current()->done();
}

/** The price of an item, or -1 for an unknown one. */
static s32 GetPrice(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? data->price : -1;
}

/** Two thirds of the price of an item, rounded up. -1 for an unknown item. */
static s32 GetMontePrice(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? (data->price * 2 + 2) / 3 : -1;
}

/** How many BP a badge needs. */
static s32 GetNeedBP(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data != nullptr ? data->needBp : 0;
}

/** The label of the message with the name of an item. */
static as::string GetLabelName(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data != nullptr ? data->labelName : nullptr);
}

/** Lets an item wait to be checked until it has fallen to the ground. Guess: from the name. */
static void SetCheckWaitFall(ItemHandle handle) {
    handle->m_CheckWaitFall = true;
    as::Context::current()->done();
}

/** Whether an item can be used on the field. */
static bool IsStatField(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return data->statField;
}

/** Gives Mario an item as if he had touched it. */
static void GetItemManual(ItemHandle handle) {
    handle->getItemManual();
    as::Context::current()->done();
}

/** The item a handle points at, or null once it is gone. */
// FAKE: two tricks that make no code: the handle the native returns counts as used elsewhere, so that its
// fields are read again, and the assume (an item is aligned) keeps this lookup apart from the one on the
// other paths.
__attribute__((always_inline)) static inline Item* EscapeResult(const ItemHandle* ret, const ItemHandle& handle) {
    FAKE_USE_VOLATILE(ret);
    Item* item = handle.get();
    __builtin_assume((reinterpret_cast<uintptr_t>(item) & 7) == 0);
    return item;
}

/** The handle that an entry function returns for its new item. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline ItemHandle CopyEntered(const ItemHandle& handle) {
    ItemHandle ret(EscapeResult(&ret, handle), util::Handle<Item>::DeferredTag());
    return ret;
}

/** CopyEntered for an item that is ready, where the result's address is not given away. */
__attribute__((always_inline)) static inline ItemHandle CopyEnteredReady(const ItemHandle& handle) {
    return ItemHandle(handle.get(), util::Handle<Item>::DeferredTag());
}

/**
 * The rest of an entry native, after it entered the item and kept it in the native's work: waits until the
 * item is ready and its actions are over.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline ItemHandle WaitItemEntry() {
    Item* item = static_cast<Item*>(as::Context::current()->m_NativeWork.getPointer());
    if (item == nullptr) {
        as::Context::current()->done();
        return ItemHandle();
    }
    ItemHandle handle(item);
    if (!item->m_StateReady) {
        as::Context::current()->wait();
        return CopyEntered(handle);
    }
    bool busy = handle->m_ActionScripts.isBusy();
    // FAKE: keeps the not-busy exit on the shared current() call.
    FAKE_BARRIER();
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
        return CopyEnteredReady(handle);
    }
    context->done();
    return CopyEnteredReady(handle);
}

/** The position at which a new item starts out. */
// FAKE: wld::fld::item::SetupParam with the position's address taken before SetupZeroPos's first-call test.
// Same layout; handed to the manager as a SetupParam.
static inline const math::Vec3& SetupEarlyPos(math::Vec3* pos) {
    FAKE_USE_VOLATILE(pos);
    return wld::fld::item::SetupZeroPos();
}
struct RecycleSetupParam {
    u8 pad_0[0x8 - 0x0] = {};
    void* mobj = nullptr;
    const char* name = nullptr;
    const char* itemId = nullptr;
    math::Vec3 pos = SetupEarlyPos(&pos);
    f32 dir = 0.0f;
    union {
        f32 moveSpeed = 0.0f;
        f32 reserved_34;
    };
    f32 speed = 1.0f;
    u8 pad_3c[0x40 - 0x3c];
    const char* getFlag = nullptr;
    s32 noEntry = 0;
    s32 fromType = wld::fld::item::FROM_TYPE_DEFAULT;
    s32 vanishType = wld::fld::item::VANISH_TYPE_NONE;
    s32 entryType = wld::fld::item::ENTRY_TYPE_NORMAL;
    u8 pad_58[0x59 - 0x58] = {};
    bool noTypeSetup = false;
    u8 pad_5a = 0;
    bool noRelateEffect = false;
    u8 pad_5c[0x60 - 0x5c];
    void* dispos = nullptr;
    f32 reserved_68 = 0.0f;
    bool outSideControl = false;
    bool gallery = false;
    u8 pad_6e[0x70 - 0x6e];
    s32 entryCount = 1;
};
static_assert(sizeof(RecycleSetupParam) == sizeof(wld::fld::item::SetupParam), "layout");
static_assert(offsetof(RecycleSetupParam, pos) == offsetof(wld::fld::item::SetupParam, pos), "layout");
static_assert(offsetof(RecycleSetupParam, entryCount) == offsetof(wld::fld::item::SetupParam, entryCount), "layout");

/** Whether `item_id` names a "KP" item, which the entries do not make. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline bool IsNoEntryItem(const as::string& item_id) {
    return item_id.substr(0, 2) == "KP";
}

/**
 * Places an item on the field, which vanishes after a while. The result is empty for the items of kind "KP".
 */
static ItemHandle Entry(const as::string& name, const as::string& id, const math::Vec3& pos) {
    if (IsNoEntryItem(id)) {
        // The "KP" items get an empty handle, and the native does not end its call.
        return ItemHandle();
    }
    if (as::Context::running()->isFirstCall()) {
        // FAKE: the early-position SetupParam, as EntryDropRecycle.
        RecycleSetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Normal;
        param.outSideControl = true;
        ItemHandle entered;
        entered = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(entered.get());
    }
    return WaitItemEntry();
}

/** Places an item as Entry does, but as one of a gallery. */
static ItemHandle EntryGallery(const as::string& name, const as::string& id, const math::Vec3& pos) {
    if (IsNoEntryItem(id)) {
        // The "KP" items get an empty handle, and the native does not end its call.
        return ItemHandle();
    }
    if (as::Context::running()->isFirstCall()) {
        // FAKE: the early-position SetupParam, as EntryDropRecycle.
        RecycleSetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Normal;
        param.outSideControl = true;
        param.gallery = true;
        ItemHandle entered;
        entered = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(entered.get());
    }
    return WaitItemEntry();
}

/** Places an item for an event. It does not vanish. */
static ItemHandle EntryForEvent(const as::string& name, const as::string& id, const math::Vec3& pos) {
    if (IsNoEntryItem(id)) {
        // The "KP" items get an empty handle, and the native does not end its call.
        return ItemHandle();
    }
    if (as::Context::running()->isFirstCall()) {
        // FAKE: the early-position SetupParam, as EntryDropRecycle.
        RecycleSetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        // Unknown: 2 is none of the script's FromType_* constants. The item jumps out, as with FromType_Default.
        param.fromType = 2;
        param.vanishType = VanishType_none;
        param.entryType = wld::fld::item::ENTRY_TYPE_NORMAL;
        param.outSideControl = true;
        ItemHandle entered;
        entered = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(entered.get());
    }
    return WaitItemEntry();
}

/** Drops an item, which vanishes after a while. */
static ItemHandle EntryDrop(const as::string& name, const as::string& id, const math::Vec3& pos) {
    if (IsNoEntryItem(id)) {
        // The "KP" items get an empty handle, and the native does not end its call.
        return ItemHandle();
    }
    if (as::Context::running()->isFirstCall()) {
        // FAKE: the early-position SetupParam, as EntryDropRecycle.
        RecycleSetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Drop;
        param.outSideControl = true;
        ItemHandle entered;
        entered = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(entered.get());
    }
    return WaitItemEntry();
}

/** Drops an item as an enemy does; it vanishes after a while. */
static ItemHandle EntryDropDiscard(const as::string& name, const as::string& id, const math::Vec3& pos) {
    if (IsNoEntryItem(id)) {
        // The "KP" items get an empty handle, and the native does not end its call.
        return ItemHandle();
    }
    if (as::Context::running()->isFirstCall()) {
        // FAKE: the early-position SetupParam, as EntryDropRecycle.
        RecycleSetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        param.fromType = FromType_Enemy;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Drop;
        param.outSideControl = true;
        ItemHandle entered;
        entered = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(entered.get());
    }
    return WaitItemEntry();
}

/** Drops an item out of a map object such as a block; it vanishes after a while. */
static ItemHandle EntryDropForMobj(const as::string& name, const as::string& id, const math::Vec3& pos,
                                   wld::fld::mobj::MobjHandle mobj) {
    ItemHandle ret;
    if (as::Context::running()->isFirstCall()) {
        wld::fld::item::SetupParam param;
        param.name = name.c_str();
        param.itemId = id.c_str();
        param.pos = pos;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Drop;
        param.outSideControl = true;
        param.mobj = mobj.get();
        ret = wld::fld::item::g_Manager->entry(&param);
        as::Context::current()->m_NativeWork.setPointer(ret.get());
    }
    Item* item = static_cast<Item*>(as::Context::current()->m_NativeWork.getPointer());
    if (item == nullptr) {
        // FAKE: cleared by setLink. `ret = ItemHandle()` would let the compiler drop the copy of the new item's
        // handle above, which the game keeps.
        ret.setLink(nullptr);
        as::Context::current()->done();
        return ret;
    }
    {
        // FAKE: the copy reads the object first and stores it last; `ret = ItemHandle(item)` gives
        // the merged fields in another order.
        ItemHandle handle(item);
        util::HandlePtr* object = handle.m_Object;
        u64 serial = handle.m_Serial;
        u32 index = handle.m_Index;
        u32 type = handle.m_Type;
        ret.m_Serial = serial;
        ret.m_Index = index;
        ret.m_Type = type;
        ret.m_Object = object;
    }
    if (!item->m_StateReady) {
        as::Context::current()->wait();
        return ret;
    }
    bool busy = ret->m_ActionScripts.isBusy();
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
    } else {
        context->done();
    }
    return ret;
}

/** The item `handle` names, or null; the empty-handle test left out (EntryDropRecycle). */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline Item* GetSlotItem(const ItemHandle& handle) {
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    Item* object = static_cast<Item*>(slot.object);
    if (object == nullptr) {
        return nullptr;
    }
    return slot.serial == handle.m_Serial ? object : nullptr;
}

/** Drops a new item in place of `source`, with the same name and origin. */
static ItemHandle EntryDropRecycle(ItemHandle source, const math::Vec3& pos) {
    ItemHandle handle;
    if (as::Context::running()->isFirstCall()) {
        // A new item in place of `source`'s, with its name, map object, placement and kind.
        RecycleSetupParam param;
        param.name = GetSlotItem(source)->m_Name;
        param.itemId = source->getId();
        param.pos = pos;
        param.vanishType = VanishType_time;
        param.entryType = EntryType_Drop;
        param.outSideControl = true;
        param.mobj = source->m_Mobj;
        param.dispos = source->m_Dispos;
        param.fromType = source->m_FromType;
        handle = wld::fld::item::g_Manager->entry(reinterpret_cast<wld::fld::item::SetupParam*>(&param));
        as::Context::current()->m_NativeWork.setPointer(handle.get());
    }
    Item* item = static_cast<Item*>(as::Context::current()->m_NativeWork.getPointer());
    if (item == nullptr) {
        // FAKE: as EntryDropForMobj, cleared with the out-of-line setLink.
        handle.setLink(nullptr);
        as::Context::current()->done();
        return handle;
    }
    {
        // FAKE: as EntryDropForMobj, the copy reads the object first and stores it last.
        ItemHandle tmp(item);
        util::HandlePtr* object = tmp.m_Object;
        u64 serial = tmp.m_Serial;
        u32 index = tmp.m_Index;
        u32 type = tmp.m_Type;
        handle.m_Serial = serial;
        handle.m_Index = index;
        handle.m_Type = type;
        handle.m_Object = object;
    }
    if (!item->m_StateReady) {
        as::Context::running()->wait();
        return handle;
    }
    bool busy = handle->m_ActionScripts.isBusy();
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
        return handle;
    }
    context->done();
    return handle;
}

/** Waits until an item is ready. */
static void WaitIsReady(ItemHandle handle) {
    Item* item = handle.get();
    if (item == nullptr) {
        as::Context::current()->done();
        return;
    }
    bool ready = item->m_StateReady;
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return;
    }
    context->done();
}

/** Puts an item on display: it stands still, and Mario does not take it by touching it. */
static void Display(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_StateManager->change(wld::fld::item::ITEM_STATE_WAIT);
    item->m_StatusFlags &= ~wld::chr::STATUS_NO_TOUCH;
    item->m_ItemFlags |= ITEM_FLG_NO_GET;
    as::Context::current()->done();
}

/** Always 0 in this version. */
static s32 GetNumDispos(const as::string& name) {
    as::Context::current()->done();
    return 0;
}

/** Always empty in this version. */
static as::string GetNameDispos(s32 index, const as::string& name) {
    as::string none("");
    return as::string(none);
}

/** The item of the map number `index`. It is always empty in this version. */
static ItemHandle GetHandleDispos(s32 index, const as::string& name) {
    // The placements are not looked up any more: the name is always empty.
    ItemHandle handle;
    as::string disposName = GetNameDispos(index, name);
    if (disposName.size() != 0) {
        auto& list = wld::fld::item::g_Manager->m_ChrList;
        const char* key = disposName.c_str();
        Item* found = nullptr;
        for (auto it = list.begin(); it != list.end(); ++it) {
            if (std::strcmp(it->m_Name, key) == 0) {
                found = wld::chr::DynamicCast<Item>(&*it);
                break;
            }
        }
        handle = ItemHandle(found);
    }
    return handle;
}

/** Takes an item away, either by its own way of ending or at once. */
static void Delete(ItemHandle handle, s32 type) {
    Item* item = handle.get();
    if (type == ITEM_DELETE_SOFT) {
        item->m_StateManager->change(wld::fld::item::ITEM_STATE_ZOMBIE);
    } else if (type == ITEM_DELETE_DIRECT) {
        item->m_StatusFlags |= wld::chr::STATUS_REMOVABLE;
    }
    as::Context::current()->done();
}

/** Lets an item vanish after a while. */
static void EnableVanish(ItemHandle handle) {
    Item* item = handle.operator->();
    f32 frames = item->m_VanishFrames;
    item->m_VanishType = wld::fld::item::VANISH_TYPE_TIME;
    item->m_Vanish.active = true;
    item->m_Vanish.hideFrame = 1;
    item->m_Vanish.timer.elapsed = 0;
    item->m_Vanish.timer.limit = static_cast<s32>(frames > 0.0f ? frames : 340.0f);
    item->m_Vanish.blink.start = 150;
    item->m_Vanish.blink.interval = 2;
    item->m_Vanish.blinkTimer = {};
    item->m_HouseOut = true;
    as::Context::current()->done();
}

/** Shows the effect and plays the sound of getting an item. */
static void PlayGetEffect(ItemHandle handle, bool use_effect, bool use_se) {
    handle->playGetEffect(use_effect, use_se);
    as::Context::current()->done();
}

/** Stops an item, so that only the script moves it. */
static void Stop(ItemHandle handle) {
    handle->m_StateManager->change(wld::fld::item::ITEM_STATE_OUT_SIDE_CONTROL);
    as::Context::current()->done();
}

/** The item lot `name`, or null. */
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

/** How many different items the list for random items `name` has. */
static s32 GetItemLotCount(const as::string& name) {
    as::Context::current()->done();
    const wld::fld::item::ItemLotData* lot = FindItemLot(name.c_str());
    return lot != nullptr ? lot->count : 0;
}

/** An item of the list for random items `name` and how likely it is. Returns whether there is one. */
static bool GetItemTable(const as::string& name, s32 index, as::string& item_id, f32& rate) {
    // Built but never used: a missing entry gives an empty id.
    as::string none("no_item");
    bool found = false;
    f32 value = 0.0f;
    if (!name.empty()) {
        const wld::fld::item::ItemLotData* lot = FindItemLot(name.c_str());
        if (lot != nullptr) {
            std::uniform_int_distribution<s32> dist(0, 0x7fff);
            u32 roll = dist(math::g_RandomEngine);
            const wld::fld::item::ItemLotData::Entry* entry = nullptr;
            if (static_cast<s32>(lot->totalWeight) >= 1) {
                if (static_cast<s32>(lot->entryNum) >= 1) {
                    // FAKE: the annotation hides the number from the optimiser.
                    s32 fixedNum = __builtin_annotation(lot->fixedNum, "fake");
                    roll %= lot->totalWeight;
                    for (s32 i = 0; i < static_cast<s32>(lot->entryNum); ++i) {
                        if (i < fixedNum) {
                            if (i == index) {
                                entry = &lot->entries[i];
                                break;
                            }
                        } else {
                            if (roll < lot->entries[i].weight) {
                                entry = &lot->entries[i];
                                break;
                            }
                            roll -= lot->entries[i].weight;
                        }
                    }
                }
            } else if (index >= 0 && index < lot->fixedNum) {
                entry = &lot->entries[index];
            }
            if (entry != nullptr) {
                const char* id = entry->itemId;
                item_id = id != nullptr ? id : "";
                value = entry->rate;
                found = true;
            }
        }
    }
    if (!found) {
        item_id = "";
        // FAKE: an empty asm hides `value` from the optimiser and reads `found`, which keeps it live up to here.
        FAKE_VALUE_FP_DEP_INT(value, found);
    }
    rate = value;
    as::Context::current()->done();
    return found;
}

/** Whether the list for random items `name` gives something that there is only once, such as a key. */
static bool IsItemSetOnceItem(const as::string& name) {
    as::Context::current()->done();
    const wld::fld::item::ItemLotData* lot = FindItemLot(name.c_str());
    if (lot == nullptr) {
        return false;
    }
    // The first entry picked: index 0, or the first weighted one.
    const wld::fld::item::ItemLotData::Entry* entry = wld::fld::item::PickLotEntry(lot, 0, 0);
    if (entry == nullptr || entry->itemId == nullptr) {
        return false;
    }
    s32 kind = wld::fld::item::GetData(entry->itemId)->kind;
    return kind >= ITEM_KIND_KEY_NORMAL && kind <= ITEM_KIND_KEY_STARSTONE;
}

/** Whether Mario has an item. */
static bool CheckPouch(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 type = KindToType(data->kind);
    wld::fld::item::Action* action = wld::fld::item::g_Manager->getAction(type);
    bool held = action->isHeld(data);
    as::Context::current()->done();
    return held;
}

/** Whether Mario has the same kind of item as this one. */
static bool CheckPouch(ItemHandle handle) {
    const wld::fld::item::ItemData* data = handle->m_Data;
    s32 type = KindToType(data->kind);
    wld::fld::item::Action* action = wld::fld::item::g_Manager->getAction(type);
    bool held = action->isHeld(data);
    as::Context::current()->done();
    return held;
}

/** Whether Mario has room for an item. Nothing is put in the pouch here. */
static bool TryAddPouch(ItemHandle handle, bool get_quick) {
    Item* item = handle.operator->();
    const wld::fld::item::ItemData* data = item->m_Data;
    bool added;
    if (get_quick) {
        s32 type = KindToType(data->kind);
        wld::fld::item::Action* action = wld::fld::item::g_Manager->getAction(type);
        added = action->canGet(data, nullptr);
    } else if (!item->m_GetItem) {
        s32 type = KindToType(data->kind);
        wld::fld::item::Action* action = wld::fld::item::g_Manager->getAction(type);
        s32 unused;
        added = action->isGettable(data, &unused);
    } else {
        added = true;
    }
    as::Context::current()->done();
    return added;
}

/** Whether Mario has room for an item. Nothing is put in the pouch here. */
static bool TryAddPouch(const as::string& item_id, bool get_quick) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 type = KindToType(data->kind);
    wld::fld::item::Action* action = wld::fld::item::g_Manager->getAction(type);
    s32 unused;
    bool added = get_quick ? action->canGet(data, nullptr) : action->isGettable(data, &unused);
    as::Context::current()->done();
    return added;
}

/** Takes an item away from Mario. Returns whether he had it. */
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

/** Whether an item is an important one, such as a key or a Crystal Star. */
static bool IsStatKeyItem(ItemHandle handle) {
    as::Context::current()->done();
    s32 kind = handle->m_Data->kind;
    return kind >= ITEM_KIND_KEY_NORMAL && kind <= ITEM_KIND_KEY_STARSTONE;
}

/** Whether an item can be used on the field. */
static bool IsStatField(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->statField;
}

/** Whether an item can be used in battle. */
static bool IsStatBattle(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->statBattle;
}

/** Uses an item of the pouch. */
static void UsePouchItem(ItemHandle handle, const as::string& item_id) {
    as::Context::current()->done();
    wld::fld::item::UseItem(ItemHandle(handle.get()), std::string(item_id.c_str()));
}

/** Whether Mario has ever had an item. */
static bool IsCollected(const as::string& item_id) {
    as::Context::current()->done();
    std::string flag = wld::fld::item::GetCollectedFlag(item_id);
    return pouch::g_Switch->getGswf(flag.c_str());
}

/** Notes that Mario has had an item. */
static void Collected(const as::string& item_id) {
    as::Context::current()->done();
    wld::fld::item::SetCollected(item_id);
}

/** Sets the script function that runs when Mario uses an item. There is room for two such items. */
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

/** Lets the usual thing happen again when Mario uses an item. Guess: from the name. */
static void SetUseEvent(const as::string& item_id) {
    as::Context::current()->done();
    wld::fld::item::g_Manager->setUseEvent(item_id);
}

/** Lets an item jump out in the direction `dir` with a given speed. */
static void GotoEntryState(ItemHandle handle, f32 dir, f32 speed) {
    if (Item* item = handle.get()) {
        item->m_Dir = dir;
        handle->m_MoveSpeed = speed;
        item = handle.get();
        item->m_TypeHandler->onEntry(item);
        // An immediate item with no get event of its own or of its data has none.
        if (item->m_GetEventName.empty() && item->m_Data->getEvent == nullptr &&
            item->m_Data->kind == ITEM_KIND_IMMEDIATELY) {
            item->m_GetEventType = wld::fld::item::GET_EVENT_NONE;
            // FAKE: no code; keeps the two stores of m_GetEventType apart.
            FAKE_BARRIER();
        } else {
            item->m_GetEventType = wld::fld::item::GET_EVENT_RUN;
        }
    }
    as::Context::current()->done();
}

/** Lets an item stand still until Mario takes it. */
static void GotoWaitState(ItemHandle handle) {
    Item* item = handle.operator->();
    item->m_StateManager->change(wld::fld::item::ITEM_STATE_WAIT);
    item->m_StatusFlags &= ~wld::chr::STATUS_NO_TOUCH;
    as::Context::current()->done();
}

/** Lets an item fall. */
static void GotoFallState(ItemHandle handle, bool) {
    handle->m_StateManager->change(wld::fld::item::ITEM_STATE_FALL);
    as::Context::current()->done();
}

/** Lets an item hop away. */
static void GotoEscapeState(ItemHandle handle) {
    handle->m_StateManager->change(wld::fld::item::ITEM_STATE_ESCAPE_BOUND);
    as::Context::current()->done();
}

/** Sets for how many frames Mario cannot take an item; less than 0 stands for the usual 30. */
static void SetNoGetCounter(ItemHandle handle, s32 count) {
    Item* item = handle.get();
    bool zero = (item->m_ItemFlags & ITEM_FLG_NO_GET_COUNTER_ZERO) != 0;
    if (count < 0) {
        // The default: 30 frames, none for an item whose counter is always zero.
        u32 flags = item->m_StatusFlags & ~wld::chr::STATUS_NO_TOUCH;
        flags |= zero ? 0 : wld::chr::STATUS_NO_TOUCH;
        count = zero ? 0 : 30;
        item->m_StatusFlags = flags;
    } else if (zero) {
        count = 0;
        item->m_StatusFlags &= ~wld::chr::STATUS_NO_TOUCH;
    } else {
        u32 noGet = count != 0 ? wld::chr::STATUS_NO_TOUCH : 0;
        item->m_StatusFlags = (item->m_StatusFlags & ~wld::chr::STATUS_NO_TOUCH) | noGet;
    }
    item->m_NoGetCounter = count;
    as::Context::current()->done();
}

/**
 * Gives Mario an item of the field, unless he is down, the status display is opening or another item is just
 * being taken.
 */
static void GetFieldItem(ItemHandle handle) {
    Item* item = handle.operator->();
    // Not while another get event runs, with Mario down, or while the status window opens.
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((item->m_GetEventType == wld::fld::item::GET_EVENT_NONE || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_ITEMGET) == 0) &&
        pouch::g_PouchData->hp > 0 &&
        ((win.flags & ui::hud::WIN_HIDDEN) != 0 || ((win.openStep == ui::hud::WIN_OPEN_STEP_CLOSED || win.openStep >= ui::hud::WIN_OPEN_STEP_USE_ITEM) &&
                                                        !win.openRequested))) {
        item->getItem(true, true);
        if (item->m_GroundInfo != nullptr) {
            item->m_GroundInfo->isResolved = false;
        }
        if (item->m_HitObj != nullptr) {
            item->m_HitObj->isResolved = false;
        }
        item->m_GroundHitIndex = -1;
        item->m_TypeHandler->startGet(item);
    }
    as::Context::current()->done();
}

/** Waits until the event that runs when Mario gets an item is over. */
static void WaitEvent(ItemHandle handle) {
    if (Item* item = handle.get()) {
        as::Context* event = item->m_GetEvent.get();
        if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
            as::Context::running()->wait();
            return;
        }
        // The get event is over: the ITEMGET flag is ignored again.
        if (item->m_ItemGetFlagTaken) {
            item->m_ItemGetFlagTaken = false;
            sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_ITEMGET;
        }
    }
    as::Context::current()->done();
}

/** Whether an item stands still and waits to be taken. */
static bool IsWait(ItemHandle handle) {
    as::Context::current()->done();
    wld::base::State<Item>* state = handle->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == wld::fld::item::ITEM_STATE_WAIT;
}

/** Whether an item is just jumping out. */
static bool IsEntryState(ItemHandle handle) {
    as::Context::current()->done();
    wld::base::State<Item>* state = handle->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == wld::fld::item::ITEM_STATE_ENTRY;
}

/** Notes that an item has been taken, or that it has not, in the saved flags. */
static void SetItemGetFlag(ItemHandle handle, bool set) {
    Item* item = handle.get();
    if (!item->m_GetFlag.empty()) {
        pouch::g_Switch->setGswf(item->m_GetFlag.c_str(), set);
    }
    as::Context::current()->done();
}

/** The map's `index`th placed item, or null without the table. */
// FAKE: `weak` keeps this a call until the link, which decides the type of ResetFlagAll's loop counter.
__attribute__((weak)) const wld::fld::item::DisposData* GetDisposItem(const fs::ElfFile* file, s32 index) {
    const wld::fld::item::DisposData* table =
        static_cast<const wld::fld::item::DisposData*>(file->getSymbol("wld::fld::data::s_disposItem"));
    return table != nullptr ? &table[index] : nullptr;
}

/**
 * The name of the flag that an item placed on a map was taken: the same as wld::fld::item::MakeDisposGetFlag.
 */
// FAKE: `weak`, as GetDisposItem: it decides which address is worked out first before the loop.
__attribute__((weak)) std::string MakePlacedItemFlag(const std::string& map, const std::string& name) {
    std::string upper(map);
    std::transform(map.begin(), map.end(), upper.begin(), ::toupper);
    return "GSWF_" + upper + "_$$ITEM_" + name;
}

/** Puts all items of the map back, by clearing the flags that they have been taken. */
static void ResetFlagAll(const as::string& map) {
    // Every placed item loses its get flag: "GSWF_", the record's map name in capitals,
    // "_$$ITEM_" and its item name; `map` is not used.
    const wld::res::ResElf* elf = wld::fld::g_Manager->m_ItemElf.get();
    if (elf != nullptr && elf->m_File != nullptr) {
        const fs::ElfFile* file = elf->m_File;
        const s32* num = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposItem_num"));
        s32 count = num != nullptr ? *num : 0;
        for (s32 i = 0; i < count; i++) {
            const wld::fld::item::DisposData* dispos = GetDisposItem(file, i);
            pouch::Switch* sw = pouch::g_Switch;
            sw->setGswf(MakePlacedItemFlag(dispos->map, dispos->name).c_str(), false);
        }
    }
    as::Context::current()->done();
}

/** The label of the message that describes an item. */
static as::string GetContentsLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->contentsLabel);
}

/** The label of the message with the name of an item. */
static as::string GetLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->labelName);
}

/** The label of the message with what Goombella says about an item. Guess: from the name. */
static as::string GetMonosiriLabel(const as::string& item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->monosiriLabel);
}

/** The name of the event that runs when Mario gets an item. */
static as::string GetItemGetEvent(ItemHandle handle) {
    as::Context::current()->done();
    return as::string(handle->m_GetEventName.c_str());
}

/** Sets the event that runs when Mario gets an item. */
static void SetItemGetEvent(ItemHandle handle, const as::string& func_name) {
    Item* item = handle.get();
    const char* name = func_name.c_str();
    item->m_GetEventName = name != nullptr ? name : "";
    if (name != nullptr) {
        item->m_GetEventType = wld::fld::item::GET_EVENT_RUN;
    }
    as::Context::current()->done();
}

/** Sets the script function that runs when Mario gets an item. */
static void SetItemGetFunc(ItemHandle handle, const as::string& func_name) {
    Item* item = handle.get();
    const char* name = func_name.c_str();
    item->m_GetFunc = name != nullptr ? name : "";
    as::Context::current()->done();
}

/** Sets the sound an item makes when it bounces. */
static void SetBoundSE(ItemHandle handle, const as::string& label) {
    Item* item = handle.get();
    if (const char* name = label.c_str()) {
        item->m_BoundSE = name;
    }
    as::Context::current()->done();
}

/** Sets the effect shown on an item as long as it is there. */
static void SetStayEffect(ItemHandle handle, const as::string& label) {
    Item* item = handle.get();
    wld::fld::item::EnterStayEffect(item, label.c_str());
    as::Context::current()->done();
}

/** Sets the effect shown on an item once it can be taken. */
static void SetGettableEffect(ItemHandle handle, const as::string& label) {
    Item* item = handle.get();
    if (const char* name = label.c_str()) {
        item->m_GettableEffect = name;
    } else {
        item->m_GettableEffect = "";
    }
    as::Context::current()->done();
}

/** The price of item number `itemIndex` of the item table, or -1 when there is none. */
static s32 GetPrice(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return data != nullptr ? data->price : -1;
}

/** The label of the name of item number `itemIndex` of the item table. */
static as::string GetLabelName(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return as::string(data != nullptr ? data->labelName : nullptr);
}

/** The id of item number `itemIndex` of the item table. */
static as::string GetId(s32 itemIndex) {
    const wld::fld::item::ItemData* data = GetDataByIndex(itemIndex);
    as::Context::current()->done();
    return as::string(data != nullptr ? data->id : nullptr);
}

/** The exact kind of an item (ITEM_KIND_*). */
static s32 GetItemKind(as::string item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 kind = data != nullptr ? data->kind : ITEM_KIND_NONE;
    as::Context::current()->done();
    return kind;
}

/** The rough kind of an item (ItemType_*). */
static s32 GetItemType(as::string item_id) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(item_id.c_str());
    s32 type = data != nullptr ? KindToType(data->kind) : ItemType_None;
    as::Context::current()->done();
    return type;
}

/** The icon of an item. */
static as::string GetItemIconId(as::string item_id) {
    const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(item_id.c_str());
    as::Context::current()->done();
    return as::string(data->icon);
}

/** Whether there are any dropped items on the field. */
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

/** Runs the script function for getting an item, for a map object that gave it. */
static void RunGetFuncForMobj(ItemHandle handle) {
    handle->runGetFuncForMobj();
    as::Context::current()->done();
}

/** Notes that an item of the map has been collected. */
static void CollectForDispos(ItemHandle handle) {
    if (const void* dispos = handle->m_Dispos) {
        dbg::mobj::g_CollectedManager->collect(static_cast<const dbg::mobj::CollectKey*>(dispos));
    }
    as::Context::current()->done();
}

/** Whether an item is hidden when the map starts. */
static bool IsFirstInvisible(ItemHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstInvisible;
}

/** Whether an item of the map is hidden when the map starts, by the map's data. */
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
