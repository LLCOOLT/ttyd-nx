// The script namespace `mobj`: map objects (entry, colours, positions, item locators, checks).

#include <cstring>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/object/obj_root.h"
#include "math/angle.h"
#include "math/vector.h"
#include "dbg/mobj_key.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/lot.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

using wld::fld::mobj::Mobj;
using wld::fld::mobj::MobjHandle;

// Script constants (registered by address).
static const s32 TexColorRED = 0;
static const s32 TexColorGREEN = 1;
static const s32 TexColorBLUE = 2;
static const s32 TexColorYELLOW = 3;
static const s32 TexColorPINK = 4;
static const s32 TexColorPURPLE = 5;
static const s32 TexColorBLACK = 6;
static const s32 TexColorORANGE = 7;
static const s32 CallBack_Init = 0;
static const s32 CallBack_ActionSt = 1;
static const s32 CallBack_ActionEd = 2;

// The textures SetColor gives the map object, by TexColor*.
static const char* const s_ColorTextures[] = {"Red", "Green", "Blue", "Yellow", "Pink", "Purple", "Black", "Orange"};

// The state LockHole changes to (MobjStateManager's constructor does not fill it).
static const wld::fld::mobj::MobjStateId MOBJ_STATE_LOCK_HOLE = static_cast<wld::fld::mobj::MobjStateId>(6);

// The collision masks of EnableShapeHitMaskParty and EnableShapeHitMaskPlayerOnly.
static const u32 HIT_MASK_PARTY = 0x31045;
static const u32 HIT_MASK_PLAYER_ONLY = 0x1;

// Ends the native call when the handle names no map object, and goes on all the same.
static void CheckHandle(const MobjHandle& handle) {
    if (handle.get() == nullptr) {
        as::Context::current()->done();
    }
}

// Where item number `index` comes out of a map object.
static math::Vec3 GetItemLct(MobjHandle handle, s32 index) {
    as::Context::current()->done();
    return handle->getItemLct(index);
}

// Makes a map object of the kind `kind`, such as a block or a switch, with a position and a
// rotation.
// 0x710060acf0
static MobjHandle Entry(const as::string& name, const as::string& kind, const math::Vec3& pos, const math::Vec3& rot) {
    as::Context::current()->done();
    wld::fld::mobj::EntryParam param;
    param.pad_40 = false;
    param.index = -1;
    param.name = name.c_str();
    param.kind = kind.c_str();
    param.pos[0] = pos.get_x();
    param.pos[1] = pos.get_y();
    param.pos[2] = pos.get_z();
    param.rot[0] = rot.get_x();
    param.rot[1] = rot.get_y();
    param.rot[2] = rot.get_z();
    param.words[0] = 0;
    param.words[1] = 0;
    param.extra = 0;
    param.dispos = nullptr;
    param.isAobj = std::strstr(kind.c_str(), "Aobj") != nullptr;
    wld::fld::mobj::Manager* manager = wld::fld::g_Manager->m_MobjManager;
    Mobj* mobj = new (manager->m_MobjAlloc.Alloc()) Mobj(manager);
    mobj->init(param);
    manager->m_ChrList.push_back(*mobj);
    return MobjHandle(mobj);
}
// The model a handle points at, and the picture for a colour.
// FAKE: gfx::Handle::operator-> with the texture name read between the slot's loads and the serial
// test (main reads it there). Not static: an internal helper would have its handle fields promoted
// to arguments (ArgumentPromotion), loaded at the call in field order.
inline wld::base::Model* ModelWithTexture(const gfx::Handle<wld::base::Model>& model, s32 color,
                                                 const char*& texture) {
    u32 index = model.m_Index;
    ::util::HandleSlot* slots = ::util::g_HandleSlots[model.m_Type];
    ::util::HandleSlot& slot = slots[index];
    wld::base::Model* object = reinterpret_cast<wld::base::Model*>(slot.object);
    u64 serial = slot.serial;
    u64 expected = model.m_Serial;
    texture = s_ColorTextures[color];
    return serial == expected ? object : nullptr;
}

// Gives a map object one of the usual colours (TexColor*).
// 0x710060af10
static void SetColor(MobjHandle handle, s32 color) {
    as::Context::current()->done();
    if (color > TexColorORANGE) {
        return;
    }
    const char* texture;
    wld::base::Model* model = ModelWithTexture(handle->m_ModelLoads.m_Model, color, texture);
    model->replaceTexture("Main_Albedo", texture);
}
// Gives a map object the picture `color_id` on its main surface.
static void SetUniqueColor(MobjHandle handle, as::string color_id) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    wld::base::Model* model = static_cast<wld::base::Model*>(mobj->m_ModelLoads.m_Model.get());
    model->replaceTexture("Main_Albedo", color_id.c_str());
}
// Where a map object stood at first.
static math::Vec3 GetOriginalPos(MobjHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}
// Sets the position of a map object.
static void SetOriginalPos(MobjHandle handle, math::Vec3 vec) {
    handle->setPos(vec.get_x(), vec.get_y(), vec.get_z());
    as::Context::current()->done();
}
// The flag's setter, inline in the original: the bool is converted where it is stored, after the
// object is loaded.
static inline void SetReactionPlayableFlag(Mobj* mobj, bool playable) {
    mobj->m_ReactionPlayable = playable;
}

// Chooses whether a map object reacts to a hit only while Mario is free to act, or always.
// 0x710060b3c0
static void SetReactionPlayable(MobjHandle handle, bool is_reaction_playable) {
    SetReactionPlayableFlag(handle.get(), is_reaction_playable);
    as::Context::current()->done();
}
// Locks a map object that is a hole. Guess: from the name.
static void LockHole(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_StateId = MOBJ_STATE_LOCK_HOLE;
        mobj->m_StateManager->change(MOBJ_STATE_LOCK_HOLE);
    }
    as::Context::current()->done();
}
// The axis of `mobj` `angle` degrees round from the camera when it turns as paper (pera types 1
// to 3), its model's world matrix row `row` when it does not turn (0, 5), else none.
// The map object of the handle's slot, looked up again through the object's own slot, without
// the serial tests (main's lookup in the chr-target natives).
static inline Mobj* GetMobjBySlot(const wld::fld::mobj::MobjHandle& handle) {
    util::HandlePtr* object = util::g_HandleSlots[handle.m_Type][handle.m_Index].object;
    u32 index = object->m_Index;
    return static_cast<Mobj*>(util::g_HandleSlots[object->m_Type][index].object);
}

// One axis of a map object in the world, turned by `angle` degrees. For a paper object it follows
// the camera.
static inline math::Vec3 GetMobjAxis(Mobj* mobj, f32 angle, s32 row) {
    switch (mobj->m_Direction.m_PeraType) {
    case 1:
    case 2:
    case 3: {
        f32 dirAngle = mobj->m_ModelLoads.m_Model->getCamAngle() + angle;
        f32 x = 0.0f;
        f32 z = 0.0f;
        math::MoveDir(x, z, 1.0f, dirAngle);
        math::Vec3 dir(0.0f, 0.0f, 0.0f);
        dir.SetX(x);
        dir.SetZ(z);
        return dir;
    }
    case 0:
    case 5: {
        math::Vec3 axis;
        axis._v = vsetq_lane_f32(0.0f, mobj->m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m.val[row], 3);
        return axis;
    }
    default:
        return math::Vec3(0.0f, 0.0f, 0.0f);
    }
}

// Whether a character stands to the right of a map object.
// 0x710060b600
static bool CheckInRight(wld::fld::mobj::MobjHandle mobj_handle, wld::chr::ChrHandle target_handle) {
    Mobj* mobj = mobj_handle.operator->();
    wld::chr::Chr* chr = target_handle.operator->();
    math::Vec3 base = mobj->m_Position;
    math::Vec3 target = chr->m_Position;
    math::Vec3 right = GetMobjAxis(mobj, 90.0f, 0);
    bool result = math::Vec3Static::Dot(target - base, right) >= 0.0f;
    as::Context::current()->done();
    return result;
}

// Whether a character stands in front of a map object.
// 0x710060b820
static bool CheckInFront(wld::fld::mobj::MobjHandle mobj_handle, wld::chr::ChrHandle target_handle) {
    math::Vec3 target = target_handle->m_Position;
    Mobj* mobj = GetMobjBySlot(mobj_handle);
    math::Vec3 base = mobj->m_Position;
    math::Vec3 front = GetMobjAxis(mobj, 180.0f, 2);
    bool result = math::Vec3Static::Dot(target - base, front) >= 0.0f;
    as::Context::current()->done();
    return result;
}

// Whether a point lies in front of a map object.
// 0x710060ba40
static bool CheckInFront(wld::fld::mobj::MobjHandle mobj_handle, math::Vec3 target_pos) {
    // The slot's object without the serial test (main's lookup here).
    u32 index = mobj_handle.m_Index;
    util::HandleSlot* slots = util::g_HandleSlots[mobj_handle.m_Type];
    math::Vec3 target = target_pos;
    Mobj* mobj = static_cast<Mobj*>(slots[index].object);
    math::Vec3 base = mobj->m_Position;
    math::Vec3 front = GetMobjAxis(mobj, 180.0f, 2);
    bool inFront = math::Vec3Static::Dot(target - base, front) >= 0.0f;
    as::Context::current()->done();
    return inFront;
}

// Waits until all map objects are ready.
// 0x710060bc30
static void WaitIsReady(MobjHandle handle) {
    // Every map object first, then the one asked for.
    for (wld::chr::Chr& chr : wld::fld::mobj::g_Manager->m_ChrList) {
        if (!chr.m_StateReady) {
            as::Context::running()->wait();
            return;
        }
    }
    Mobj* mobj = handle.get();
    if (mobj != nullptr) {
        bool ready = mobj->m_StateReady;
        as::Context* context = as::Context::current();
        if (!ready) {
            context->wait();
            return;
        }
        context->done();
        return;
    }
    as::Context::current()->done();
}
// Whether the saved flag of a map object is set, such as for a block that is used up.
static bool CheckFlag(MobjHandle handle) {
    as::Context::current()->done();
    return dbg::mobj::GetFlag(handle->m_Dispos);
}
// Sets the saved flag of a map object.
static void SetFlag(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::SetFlag(handle->m_Dispos, true);
}
// Clears the saved flag of a map object.
static void ResetFlag(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::SetFlag(handle->m_Dispos, false);
}
// The saved state of a map object that is a switch.
static s32 CheckSwitch(MobjHandle handle) {
    as::Context::current()->done();
    return dbg::mobj::GetSwitch(handle->m_Dispos);
}
// Sets the saved state of a map object that is a switch.
static void SetSwitch(MobjHandle handle, s32 val) {
    dbg::mobj::SetSwitch(handle->m_Dispos, val);
    as::Context::current()->done();
}
// Sets the saved state of a map object that is a switch back to 0.
static void ResetSwitch(MobjHandle handle) {
    dbg::mobj::SetSwitch(handle->m_Dispos, 0);
    as::Context::current()->done();
}
// The item lot `name` of the field data, or null (as item::GetItemLotCount finds it).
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

// Whether the next item of a map object is one that there is only once, such as a key.
// 0x710060c360
static bool IsNextSetOnceItem(MobjHandle handle) {
    as::Context::current()->done();
    Mobj* mobj = handle.operator->();
    dbg::mobj::ObjectKey* dispos = mobj->m_Dispos;
    if (dispos == nullptr || dispos->itemSets[0].id == nullptr) {
        return false;
    }
    // FAKE: the sets' address as a byte offset of the record, not `dispos->itemSets`: a GEP
    // apart from the id test's, so it is computed next to the call (`add x1, x8, #0x60`) instead
    // of being folded into the test's load (`ldr x8, [x1, #0x60]!`).
    const wld::fld::mobj::MobjItemSet* set =
        mobj->getItemSet(reinterpret_cast<const wld::fld::mobj::MobjItemSet*>(
            reinterpret_cast<const u8*>(dispos) + offsetof(dbg::mobj::ObjectKey, itemSets)));
    if (set == nullptr || set->id == nullptr) {
        return false;
    }
    const wld::fld::item::ItemLotData* lot = FindItemLot(set->id);
    if (lot == nullptr) {
        return false;
    }
    // The entry the lot gives first: index 0, or the first one with weight.
    const wld::fld::item::ItemLotData::Entry* entry = wld::fld::item::PickLotEntry(lot, 0, 0);
    if (entry == nullptr || entry->itemId == nullptr) {
        return false;
    }
    s32 kind = wld::fld::item::GetData(entry->itemId)->kind;
    return static_cast<u32>(kind - 1) < 4;
}
// Whether the map gives a map object items of its own.
static bool IsDisposItemSet(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::ObjectKey* dispos = handle->m_Dispos;
    if (dispos != nullptr && dispos->itemSets[0].id != nullptr) {
        return true;
    }
    return false;
}
// How many points a map object has where items come out.
static s32 GetItemLctCount(MobjHandle handle) {
    as::Context::current()->done();
    return handle->m_ItemLctNames.size();
}
// The name of the point number `index` where items come out of a map object.
static as::string GetItemLctName(MobjHandle handle, s32 index) {
    as::Context::current()->done();
    return handle->m_ItemLctNames.at(index);
}
// The bone of the item appear locator in the skeleton of `mobj`'s render object (the one its
// locator manager follows), or -1.
static inline s32 FindItemAppearBone(Mobj* mobj, gfx::lct::Manager*& locators) {
    const char* name = mobj->m_Dispos->itemAppearLct;
    locators = mobj->m_ModelLoads.m_Model->getObj()->m_Locators;
    return gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
}

// Whether the point where a map object's item appears can be found.
// 0x710060c930
static bool CheckItemAppearLct(MobjHandle handle) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    gfx::lct::Manager* locators;
    s32 bone = FindItemAppearBone(mobj, locators);
    if (bone < 0 || bone >= locators->m_Skeleton->GetBoneCount()) {
        return false;
    }
    return locators->m_Skeleton->GetWorldMtxArray() != nullptr;
}

// Where a map object's item appears.
// 0x710060ca70
static math::Vec3 GetItemAppearLct(MobjHandle handle) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    const char* name = mobj->m_Dispos->itemAppearLct;
    math::Vec3 pos;
    gfx::lct::Manager* locators = mobj->m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
    bool found = bone >= 0 && bone < locators->m_Skeleton->GetBoneCount() &&
                 locators->m_Skeleton->GetWorldMtxArray() != nullptr;
    if (found) {
        // The translation of the bone's world matrix.
        pos = math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[bone]._m.val[3]);
    }
    // No locator: the map object's own position.
    return found ? pos : mobj->m_Position;
}

// The item list that a map object gives its next item from. Unknown: what `tableNo` does.
// 0x710060cbe0
static as::string GetItemSetID(MobjHandle handle, s32 tableNo) {
    Mobj* mobj = handle.operator->();
    // The dispos record's item set, else the kind's.
    const wld::fld::mobj::MobjItemSet* sets = nullptr;
    if (mobj->m_Dispos != nullptr && mobj->m_Dispos->itemSets[0].id != nullptr) {
        sets = reinterpret_cast<const wld::fld::mobj::MobjItemSet*>(mobj->m_Dispos->itemSets);
    } else if (mobj->m_Data != nullptr && mobj->m_Data->itemSets[0].id != nullptr) {
        sets = mobj->m_Data->itemSets;
    }
    const wld::fld::mobj::MobjItemSet* set = sets != nullptr ? mobj->getItemSet(sets) : nullptr;
    if (set != nullptr) {
        const wld::fld::mobj::MobjItemSet& entry = set[tableNo];
        bool named = entry.id != nullptr;
        as::Context::current()->done();
        return as::string(named ? entry.id : "");
    }
    as::Context::current()->done();
    return as::string("");
}
// Counts one more item that a map object has given.
static void IncItemSetEntryCount(MobjHandle handle) {
    as::Context::current()->done();
    handle->incItemSetEntryCount();
}
// Sets the count of the items that a map object has given back to 0.
static void ResetItemSetEntryCount(MobjHandle handle) {
    as::Context::current()->done();
    handle->resetItemSetEntryCount();
}
// Sets the direction in which items come out of a map object, and how far it may differ, in
// degrees.
static void SetItemDir(MobjHandle handle, f32 dir, f32 range) {
    Mobj* mobj = handle.operator->();
    mobj->m_ItemDir = dir;
    mobj->m_ItemDirRange = range;
    as::Context::current()->done();
}
// Sets the speed at which items come out of a map object.
static void SetItemSpd(MobjHandle handle, f32 spd) {
    handle->m_ItemSpd = spd;
    as::Context::current()->done();
}
// The lower limit of the direction in which items come out of a map object, 0 when none is set.
static f32 GetItemDirMin(MobjHandle handle) {
    Mobj* mobj = handle.operator->();
    f32 dir = 0.0f;
    if (mobj->m_ItemDir >= 0.0f) {
        if (mobj->m_ItemDirRange > 0.0f) {
            dir = mobj->m_ItemDir - mobj->m_ItemDirRange;
        } else {
            dir = mobj->m_ItemDir;
        }
    }
    as::Context::current()->done();
    return dir;
}
// The upper limit of the direction in which items come out of a map object, 360 when none is set.
static f32 GetItemDirMax(MobjHandle handle) {
    Mobj* mobj = handle.operator->();
    f32 dir = mobj->m_ItemDir;
    if (dir >= 0.0f) {
        if (mobj->m_ItemDirRange > 0.0f) {
            dir += mobj->m_ItemDirRange;
        }
    } else {
        dir = 360.0f;
    }
    as::Context::current()->done();
    return dir;
}
// The speed at which items come out of a map object, 0.1 when none is set.
static f32 GetItemSpd(MobjHandle handle) {
    f32 spd = handle->m_ItemSpd;
    as::Context::current()->done();
    if (!(spd >= 0.0f)) {
        spd = 0.1f;
    }
    return spd;
}
// Work variable `index` of a map object, for its script.
static as::Variable& GetWorkVariable(MobjHandle handle, u32 index) {
    as::Context::current()->done();
    return handle.get()->m_WorkVariables[index];
}
// Sets work variable `index` of a map object.
static void SetWorkVariable(MobjHandle handle, u32 index, as::Variable& value) {
    handle.get()->m_WorkVariables[index].setVariable(value);
    as::Context::current()->done();
}
// Whether a map object is still reacting to a hit.
static bool CheckReaction(MobjHandle handle) {
    CheckHandle(handle);
    as::Context::current()->done();
    as::Context* reaction = handle->m_EndContext.get();
    return reaction != nullptr && reaction->m_State == as::Context::STATE_RUNNING;
}
// Waits until a map object has finished reacting to a hit.
static void WaitReaction(MobjHandle handle) {
    CheckHandle(handle);
    as::NativeResult result = as::NATIVE_DONE;
    as::Context* reaction = handle->m_EndContext.get();
    if (reaction != nullptr && reaction->m_State == as::Context::STATE_RUNNING) {
        result = as::NATIVE_SUSPEND;
    }
    as::Context::current()->end(result);
}
// Lets a map object react again before its script for the last hit has ended. The next hit then stops
// that script.
static void PermitReaction(MobjHandle handle) {
    CheckHandle(handle);
    handle->m_ReactionPermitted = true;
    as::Context::current()->done();
}
// Lets a map object react as if it had been hit at `hit_place`.
static void DirectReaction(MobjHandle handle, s32 hit_place) {
    if (Mobj* mobj = handle.get()) {
        mobj->directReaction(hit_place, true);
        return;
    }
    as::Context::current()->done();
}
// Lets a map object run the script function `action` instead of its usual one when it is hit.
static void SwitchAction(MobjHandle handle, as::string action) {
    Mobj* mobj = handle.get();
    mobj->setSwitchAction(action.c_str());
    as::Context::current()->done();
}
// Lets a map object run its usual script function again when it is hit.
static void resetSwitchAction(MobjHandle handle) {
    handle.get()->m_SwitchAction.clear();
    as::Context::current()->done();
}
// Hides a map object and removes it. With `direct` this happens at once, else by its own way of
// ending.
static void Delete(MobjHandle handle, bool direct) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_ModelLoads.m_Model->m_Visible = false;
        mobj = handle.get();
        if (direct) {
            mobj->m_StatusFlags |= wld::chr::STATUS_REMOVABLE;
        } else {
            mobj->m_StateId = wld::fld::mobj::MOBJ_STATE_ZOMBIE;
            mobj->m_StateManager->change(wld::fld::mobj::MOBJ_STATE_ZOMBIE);
        }
    }
    as::Context::current()->done();
}
// Whether a map object vanishes when the camera comes near.
static bool IsNearHide(wld::fld::mobj::MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        return mobj->m_ModelLoads.m_Model->getObj()->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
    }
    as::Context::current()->done();
    return false;
}
// The script function that the map gives a map object for a moment (CallBack_*).
static as::string GetCallBack(MobjHandle handle, s32 no) {
    as::string func("");
    if (Mobj* mobj = handle.get()) {
        if (const char* name = mobj->m_Dispos->callBacks[no]) {
            func = name;
        }
    }
    as::Context::current()->done();
    return func;
}
// Keeps the name of a script function with a map object, in one of five places.
// 0x710060e3e0
static void SetReserveScriptFunc(wld::fld::mobj::MobjHandle handle, s32 no, as::string name) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        std::string func(name.c_str());
        if (static_cast<u8>(no) < 5) {
            mobj->m_ReserveScriptFuncs[static_cast<u8>(no)] = func;
        }
    }
}

// The name of the script function kept in place `no` of a map object.
// 0x710060e5d0
static as::string GetReserveScriptFunc(wld::fld::mobj::MobjHandle handle, s32 no) {
    as::string name("");
    if (Mobj* mobj = handle.get()) {
        std::string func =
            static_cast<u8>(no) >= 5 ? std::string("") : mobj->m_ReserveScriptFuncs[static_cast<u8>(no)];
        name = func.c_str();
    }
    as::Context::current()->done();
    return name;
}
// Inline in the original: the bool is converted where it is stored, after the work is loaded.
static inline void SetResultBool(as::Variable* work, bool result) {
    work->refBool() = result;
}

// Sets the result of a map object's script, as true or false.
// 0x710060e760
static void SetResult(MobjHandle handle, bool result) {
    if (Mobj* mobj = handle.get()) {
        SetResultBool(mobj->m_Works[0], result);
    }
    as::Context::current()->done();
}
// Sets the result of a map object's script, as a number.
static void SetResult(MobjHandle handle, s32 result) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Works[0]->setInt(result);
    }
    as::Context::current()->done();
}
// Lets partners bump into a map object too.
static void EnableShapeHitMaskParty(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_HitShape->setCollideMask(HIT_MASK_PARTY);
    }
    as::Context::current()->done();
}
// Lets only Mario bump into a map object.
static void EnableShapeHitMaskPlayerOnly(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_HitShape->setCollideMask(HIT_MASK_PLAYER_ONLY);
    }
    as::Context::current()->done();
}
// The flag's setter, inline in the original: the bool is converted where it is stored, after the
// object is loaded.
static inline void SetAccessFromPartyDisabled(wld::fld::mobj::Manager* manager, bool disable) {
    manager->m_AccessFromPartyDisabled = disable;
}

// Keeps the partners' abilities from reaching map objects, or not.
// 0x710060ecd0
static void SetDisableAccessFromPartyAbility(bool disable) {
    as::Context::current()->done();
    SetAccessFromPartyDisabled(wld::fld::mobj::g_Manager, disable);
}

// Whether something stands on a map object.
// 0x710060ed90
static bool FloorKururin_Check(wld::fld::mobj::MobjHandle handle) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    // Whether something stands on the map object: a contact of its shapes at the foot.
    collision::object::ObjRoot* obj = reinterpret_cast<collision::object::ObjRoot*>(mobj->m_HitShape);
    std::vector<collision::hit::HitInfoUnit*>& units = obj->m_HitInfos.m_Units;
    for (collision::hit::HitInfoUnit* unit : units) {
        const collision::result::ResultHitPlace* place = unit->GetResult<collision::result::ResultHitPlace>();
        if (place != nullptr && place->m_Place == 0) {
            return true;
        }
    }
    return false;
}

// Changes the additional picture on a map object's model.
// 0x710060eed0
static void SetMultimapTexture(wld::fld::mobj::MobjHandle handle, const as::string& textureName) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->setMultimapTexture(textureName.c_str());
    }
}

// Changes the additional picture of one material of a map object's model.
// 0x710060f0a0
static void SetMultimapTextureDirect(wld::fld::mobj::MobjHandle handle, const as::string& materialName,
                                     const as::string& textureName) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->setMultimapTextureDirect(materialName.c_str(), textureName.c_str());
    }
}
// Lets the parts of a map object's model that an animation hides shrink to nothing instead. Guess:
// from the name.
static void SetVisibilityAnimToScaleFlag(MobjHandle handle, bool enable) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_ModelLoads.m_Model->getObj()->m_VisibilityAnimToScale = enable;
    }
}
// Lets a map object react when a shell hits it, or not.
static void SetKouraHitReaction(MobjHandle handle, bool enable) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_KouraHitReaction = enable;
    }
}
// Whether a map object reacts when a shell hits it.
static bool IsKouraHitReaction(MobjHandle handle) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        return mobj->m_KouraHitReaction;
    }
    return false;
}
// Whether `name` is the usual name of the function that runs on a hit.
// 0x7100610380
// FAKE: noinline: main calls it from IsHoveChuchurinaItem.
__attribute__((noinline)) static bool IsActionName(const std::string& name) {
    return name == "action";
}

// Whether a map object is one that Ms. Mowz can set off.
// 0x710060f660
static bool IsHoveChuchurinaItem(wld::fld::mobj::MobjHandle handle) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    if (mobj != nullptr && mobj->m_Data != nullptr) {
        const wld::fld::mobj::MobjData* data = mobj->m_Data;
        if (data->script != nullptr && data->funcAction != nullptr) {
            // The kinds whose action the partner's slap sets off.
            if ((std::string(data->script) == "default/mobj_default_reactionOnly" &&
                 std::string(data->funcAction).find("action") != std::string::npos) ||
                (std::string(data->script) == "default/mobj_default_rsh" &&
                 std::string(data->funcAction) == "action") ||
                (std::string(data->script) == "mobj_BarrelBomb" &&
                 std::string(data->funcAction) == "action") ||
                (std::string(data->script) == "mobj_CloudWind" &&
                 std::string(data->funcAction) == "action") ||
                // FAKE: branch weight: makes the Locker arm cold (< 2% of entry), so the funcAction
                // string's __init stays a call there as in main.
                (__builtin_expect_with_probability(std::string(data->script) == "mobj_Locker", 1, 0.35) &&
                 IsActionName(std::string(data->funcAction)))) {
                return true;
            }
        }
    }
    return false;
}
// Lets a map object react even when Mario is not free to set it off.
static void SetReactionNoCheckPlayer(MobjHandle handle, bool v) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_ReactionNoCheckPlayer = v;
    }
}
// The script function that a map object of this kind runs when it is hit.
static as::string GetFuncAction(MobjHandle handle) {
    as::string func("");
    if (Mobj* mobj = handle.get()) {
        if (const char* name = mobj->m_Data->funcAction) {
            func = name;
        }
    }
    as::Context::current()->done();
    return func;
}

static as::RegisterGlobalProperty s_TexColorRED("mobj", "const as_s32 TexColorRED", &TexColorRED);
static as::RegisterGlobalProperty s_TexColorGREEN("mobj", "const as_s32 TexColorGREEN", &TexColorGREEN);
static as::RegisterGlobalProperty s_TexColorBLUE("mobj", "const as_s32 TexColorBLUE", &TexColorBLUE);
static as::RegisterGlobalProperty s_TexColorYELLOW("mobj", "const as_s32 TexColorYELLOW", &TexColorYELLOW);
static as::RegisterGlobalProperty s_TexColorPINK("mobj", "const as_s32 TexColorPINK", &TexColorPINK);
static as::RegisterGlobalProperty s_TexColorPURPLE("mobj", "const as_s32 TexColorPURPLE", &TexColorPURPLE);
static as::RegisterGlobalProperty s_TexColorBLACK("mobj", "const as_s32 TexColorBLACK", &TexColorBLACK);
static as::RegisterGlobalProperty s_TexColorORANGE("mobj", "const as_s32 TexColorORANGE", &TexColorORANGE);
static as::RegisterGlobalProperty s_CallBack_Init("mobj", "const as_s32 CallBack_Init", &CallBack_Init);
static as::RegisterGlobalProperty s_CallBack_ActionSt("mobj", "const as_s32 CallBack_ActionSt", &CallBack_ActionSt);
static as::RegisterGlobalProperty s_CallBack_ActionEd("mobj", "const as_s32 CallBack_ActionEd", &CallBack_ActionEd);
static as::RegisterGlobalFunction s_Entry("mobj", asFUNCTION(Entry), "Handle Entry(const string &name, const string &id, const math::Vec3& pos=math::Vec3(0.0f, 0.0f, 0.0f), const math::Vec3& dir=math::Vec3(0.0f, 0.0f, 0.0f))");
static as::RegisterGlobalFunction s_SetColor("mobj", asFUNCTION(SetColor), "void SetColor(Handle handle, as_s32 color)");
static as::RegisterGlobalFunction s_SetUniqueColor("mobj", asFUNCTION(SetUniqueColor), "void SetUniqueColor(Handle handle, string color_id)");
static as::RegisterGlobalFunction s_GetOriginalPos("mobj", asFUNCTION(GetOriginalPos), "math::Vec3 GetOriginalPos(Handle handle)");
static as::RegisterGlobalFunction s_SetOriginalPos("mobj", asFUNCTION(SetOriginalPos), "void SetOriginalPos(Handle handle, math::Vec3 vec)");
static as::RegisterGlobalFunction s_SetReactionPlayable("mobj", asFUNCTION(SetReactionPlayable), "void SetReactionPlayable(Handle handle, bool is_reaction_playable)");
static as::RegisterGlobalFunction s_LockHole("mobj", asFUNCTION(LockHole), "void LockHole(Handle handle)");
static as::RegisterGlobalFunction s_CheckInRight("mobj", asFUNCTION(CheckInRight), "bool CheckInRight(mobj::Handle mobj_handle, chr::Handle target_handle)");
static as::RegisterGlobalFunction s_CheckInFront("mobj", asFUNCTIONPR(CheckInFront, (wld::fld::mobj::MobjHandle, wld::chr::ChrHandle), bool), "bool CheckInFront(mobj::Handle mobj_handle, chr::Handle target_handle)");
static as::RegisterGlobalFunction s_CheckInFront2("mobj", asFUNCTIONPR(CheckInFront, (wld::fld::mobj::MobjHandle, math::Vec3), bool), "bool CheckInFront(mobj::Handle mobj_handle, math::Vec3 target_pos)");
static as::RegisterGlobalFunction s_WaitIsReady("mobj", asFUNCTION(WaitIsReady), "void WaitIsReady(Handle handle)");
static as::RegisterGlobalFunction s_CheckFlag("mobj", asFUNCTION(CheckFlag), "bool CheckFlag(Handle handle)");
static as::RegisterGlobalFunction s_SetFlag("mobj", asFUNCTION(SetFlag), "void SetFlag(Handle handle)");
static as::RegisterGlobalFunction s_ResetFlag("mobj", asFUNCTION(ResetFlag), "void ResetFlag(Handle handle)");
static as::RegisterGlobalFunction s_CheckSwitch("mobj", asFUNCTION(CheckSwitch), "int CheckSwitch(Handle handle)");
static as::RegisterGlobalFunction s_SetSwitch("mobj", asFUNCTION(SetSwitch), "void SetSwitch(Handle handle, int val)");
static as::RegisterGlobalFunction s_ResetSwitch("mobj", asFUNCTION(ResetSwitch), "void ResetSwitch(Handle handle)");
static as::RegisterGlobalFunction s_IsNextSetOnceItem("mobj", asFUNCTION(IsNextSetOnceItem), "bool IsNextSetOnceItem(Handle handle)");
static as::RegisterGlobalFunction s_IsDisposItemSet("mobj", asFUNCTION(IsDisposItemSet), "bool IsDisposItemSet(Handle handle)");
static as::RegisterGlobalFunction s_GetItemLctCount("mobj", asFUNCTION(GetItemLctCount), "int GetItemLctCount(Handle handle)");
static as::RegisterGlobalFunction s_GetItemLct("mobj", asFUNCTION(GetItemLct), "math::Vec3 GetItemLct(Handle handle, int index = 0)");
static as::RegisterGlobalFunction s_GetItemLctName("mobj", asFUNCTION(GetItemLctName), "as::string GetItemLctName(Handle handle, int index = 0)");
static as::RegisterGlobalFunction s_CheckItemAppearLct("mobj", asFUNCTION(CheckItemAppearLct), "bool CheckItemAppearLct(Handle handle)");
static as::RegisterGlobalFunction s_GetItemAppearLct("mobj", asFUNCTION(GetItemAppearLct), "math::Vec3 GetItemAppearLct(Handle handle)");
static as::RegisterGlobalFunction s_GetItemSetID("mobj", asFUNCTION(GetItemSetID), "as::string GetItemSetID( Handle handle, int tableNo = 0 )");
static as::RegisterGlobalFunction s_IncItemSetEntryCount("mobj", asFUNCTION(IncItemSetEntryCount), "void IncItemSetEntryCount(Handle handle)");
static as::RegisterGlobalFunction s_ResetItemSetEntryCount("mobj", asFUNCTION(ResetItemSetEntryCount), "void ResetItemSetEntryCount(Handle handle)");
static as::RegisterGlobalFunction s_SetItemDir("mobj", asFUNCTION(SetItemDir), "void SetItemDir(Handle handle, f32 dir, f32 range)");
static as::RegisterGlobalFunction s_SetItemSpd("mobj", asFUNCTION(SetItemSpd), "void SetItemSpd(Handle handle, f32 spd)");
static as::RegisterGlobalFunction s_GetItemDirMin("mobj", asFUNCTION(GetItemDirMin), "f32 GetItemDirMin(Handle handle)");
static as::RegisterGlobalFunction s_GetItemDirMax("mobj", asFUNCTION(GetItemDirMax), "f32 GetItemDirMax(Handle handle)");
static as::RegisterGlobalFunction s_GetItemSpd("mobj", asFUNCTION(GetItemSpd), "f32 GetItemSpd(Handle handle)");
static as::RegisterGlobalFunction s_GetWorkVariable("mobj", asFUNCTION(GetWorkVariable), "as::Variable& GetWorkVariable(Handle handle, int index)");
static as::RegisterGlobalFunction s_SetWorkVariable("mobj", asFUNCTION(SetWorkVariable), "void SetWorkVariable(Handle handle, int index, as::Variable& value)");
static as::RegisterGlobalFunction s_CheckReaction("mobj", asFUNCTION(CheckReaction), "bool CheckReaction(Handle handle)");
static as::RegisterGlobalFunction s_WaitReaction("mobj", asFUNCTION(WaitReaction), "void WaitReaction(Handle handle)");
static as::RegisterGlobalFunction s_PermitReaction("mobj", asFUNCTION(PermitReaction), "void PermitReaction(Handle handle)");
static as::RegisterGlobalFunction s_DirectReaction("mobj", asFUNCTION(DirectReaction), "void DirectReaction(Handle handle, int hit_place)");
static as::RegisterGlobalFunction s_SwitchAction("mobj", asFUNCTION(SwitchAction), "void SwitchAction(Handle handle, string)");
static as::RegisterGlobalFunction s_resetSwitchAction("mobj", asFUNCTION(resetSwitchAction), "void resetSwitchAction(Handle handle)");
static as::RegisterGlobalFunction s_Delete("mobj", asFUNCTION(Delete), "void Delete(Handle handle, bool direct=false)");
static as::RegisterGlobalFunction s_IsNearHide("mobj", asFUNCTION(IsNearHide), "bool IsNearHide(mobj::Handle handle)");
static as::RegisterGlobalFunction s_GetCallBack("mobj", asFUNCTION(GetCallBack), "string GetCallBack(mobj::Handle handle, int no)");
static as::RegisterGlobalFunction s_SetReserveScriptFunc("mobj", asFUNCTION(SetReserveScriptFunc), "void SetReserveScriptFunc(mobj::Handle handle, int no, string name)");
static as::RegisterGlobalFunction s_GetReserveScriptFunc("mobj", asFUNCTION(GetReserveScriptFunc), "string GetReserveScriptFunc(mobj::Handle handle, int no)");
static as::RegisterGlobalFunction s_SetResult("mobj", asFUNCTIONPR(SetResult, (wld::fld::mobj::MobjHandle, bool), void), "void SetResult(mobj::Handle handle, bool result)");
static as::RegisterGlobalFunction s_SetResult2("mobj", asFUNCTIONPR(SetResult, (wld::fld::mobj::MobjHandle, s32), void), "void SetResult(mobj::Handle handle, int result)");
static as::RegisterGlobalFunction s_EnableShapeHitMaskParty("mobj", asFUNCTION(EnableShapeHitMaskParty), "void EnableShapeHitMaskParty(mobj::Handle handle)");
static as::RegisterGlobalFunction s_EnableShapeHitMaskPlayerOnly("mobj", asFUNCTION(EnableShapeHitMaskPlayerOnly), "void EnableShapeHitMaskPlayerOnly(mobj::Handle handle)");
static as::RegisterGlobalFunction s_SetDisableAccessFromPartyAbility("mobj", asFUNCTION(SetDisableAccessFromPartyAbility), "void SetDisableAccessFromPartyAbility(bool disable)");
static as::RegisterGlobalFunction s_FloorKururin_Check("mobj", asFUNCTION(FloorKururin_Check), "bool FloorKururin_Check(mobj::Handle handle)");
static as::RegisterGlobalFunction s_SetMultimapTexture("mobj", asFUNCTION(SetMultimapTexture), "void SetMultimapTexture(mobj::Handle handle, const string& textureName)");
static as::RegisterGlobalFunction s_SetMultimapTextureDirect("mobj", asFUNCTION(SetMultimapTextureDirect), "void SetMultimapTextureDirect(mobj::Handle handle, const string& materialName, const string& textureName)");
static as::RegisterGlobalFunction s_SetVisibilityAnimToScaleFlag("mobj", asFUNCTION(SetVisibilityAnimToScaleFlag), "void SetVisibilityAnimToScaleFlag(mobj::Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetKouraHitReaction("mobj", asFUNCTION(SetKouraHitReaction), "void SetKouraHitReaction(mobj::Handle handle, bool enable)");
static as::RegisterGlobalFunction s_IsKouraHitReaction("mobj", asFUNCTION(IsKouraHitReaction), "bool IsKouraHitReaction(mobj::Handle handle)");
static as::RegisterGlobalFunction s_IsHoveChuchurinaItem("mobj", asFUNCTION(IsHoveChuchurinaItem), "bool IsHoveChuchurinaItem(mobj::Handle handle)");
static as::RegisterGlobalFunction s_SetReactionNoCheckPlayer("mobj", asFUNCTION(SetReactionNoCheckPlayer), "void SetReactionNoCheckPlayer(mobj::Handle handle, bool v)");
static as::RegisterGlobalFunction s_GetFuncAction("mobj", asFUNCTION(GetFuncAction), "string GetFuncAction(mobj::Handle handle)");
