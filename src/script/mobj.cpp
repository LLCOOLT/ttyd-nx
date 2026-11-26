// The script namespace `mobj`: map objects (entry, colours, positions, item locators, checks).

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "dbg/mobj_key.h"
#include "wld/base/model.h"
#include "wld/fld/mobj/mobj.h"

using wld::fld::mobj::Mobj;
using wld::fld::mobj::MobjHandle;

#define HIDDEN __attribute__((visibility("hidden")))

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

static math::Vec3 GetItemLct(MobjHandle handle, s32 index) {
    as::Context::current()->done();
    return handle->getItemLct(index);
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN MobjHandle Entry(const as::string&, const as::string&, const math::Vec3&, const math::Vec3&);
static void SetColor(MobjHandle handle, s32 color) {
    as::Context::current()->done();
    if (color > TexColorORANGE) {
        return;
    }
    handle->m_Model->replaceTexture("Main_Albedo", s_ColorTextures[color]);
}
static void SetUniqueColor(MobjHandle handle, as::string color_id) {
    as::Context::current()->done();
    Mobj* mobj = handle.get();
    wld::base::Model* model = static_cast<wld::base::Model*>(mobj->m_Model.get());
    model->replaceTexture("Main_Albedo", color_id.c_str());
}
static math::Vec3 GetOriginalPos(MobjHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}
static void SetOriginalPos(MobjHandle handle, math::Vec3 vec) {
    handle->setPos(vec.get_x(), vec.get_y(), vec.get_z());
    as::Context::current()->done();
}
static void SetReactionPlayable(MobjHandle handle, bool is_reaction_playable) {
    handle->m_ReactionPlayable = is_reaction_playable;
    as::Context::current()->done();
}
static void LockHole(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_StateId = MOBJ_STATE_LOCK_HOLE;
        mobj->m_StateManager->change(MOBJ_STATE_LOCK_HOLE);
    }
    as::Context::current()->done();
}
HIDDEN bool CheckInRight(wld::fld::mobj::MobjHandle, wld::chr::ChrHandle);
HIDDEN bool CheckInFront(wld::fld::mobj::MobjHandle, wld::chr::ChrHandle);
HIDDEN bool CheckInFront(wld::fld::mobj::MobjHandle, math::Vec3);
HIDDEN void WaitIsReady(MobjHandle);
static bool CheckFlag(MobjHandle handle) {
    as::Context::current()->done();
    return dbg::mobj::GetFlag(handle->m_Dispos);
}
static void SetFlag(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::SetFlag(handle->m_Dispos, true);
}
static void ResetFlag(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::SetFlag(handle->m_Dispos, false);
}
static s32 CheckSwitch(MobjHandle handle) {
    as::Context::current()->done();
    return dbg::mobj::GetSwitch(handle->m_Dispos);
}
static void SetSwitch(MobjHandle handle, s32 val) {
    dbg::mobj::SetSwitch(handle->m_Dispos, val);
    as::Context::current()->done();
}
static void ResetSwitch(MobjHandle handle) {
    dbg::mobj::SetSwitch(handle->m_Dispos, 0);
    as::Context::current()->done();
}
HIDDEN bool IsNextSetOnceItem(MobjHandle);
static bool IsDisposItemSet(MobjHandle handle) {
    as::Context::current()->done();
    dbg::mobj::ObjectKey* dispos = handle->m_Dispos;
    return dispos != nullptr && dispos->itemSetId != nullptr;
}
static s32 GetItemLctCount(MobjHandle handle) {
    as::Context::current()->done();
    return handle->m_ItemLctNames.size();
}
static as::string GetItemLctName(MobjHandle handle, s32 index) {
    as::Context::current()->done();
    return handle->m_ItemLctNames.at(index);
}
HIDDEN bool CheckItemAppearLct(MobjHandle);
HIDDEN math::Vec3 GetItemAppearLct(MobjHandle);
HIDDEN as::string GetItemSetID(MobjHandle, s32);
static void IncItemSetEntryCount(MobjHandle handle) {
    as::Context::current()->done();
    handle->incItemSetEntryCount();
}
static void ResetItemSetEntryCount(MobjHandle handle) {
    as::Context::current()->done();
    handle->resetItemSetEntryCount();
}
static void SetItemDir(MobjHandle handle, f32 dir, f32 range) {
    Mobj* mobj = handle.operator->();
    mobj->m_ItemDir = dir;
    mobj->m_ItemDirRange = range;
    as::Context::current()->done();
}
static void SetItemSpd(MobjHandle handle, f32 spd) {
    handle->m_ItemSpd = spd;
    as::Context::current()->done();
}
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
static f32 GetItemSpd(MobjHandle handle) {
    f32 spd = handle->m_ItemSpd;
    as::Context::current()->done();
    if (!(spd >= 0.0f)) {
        spd = 0.1f;
    }
    return spd;
}
static as::Variable& GetWorkVariable(MobjHandle handle, u32 index) {
    as::Context::current()->done();
    return handle.get()->m_WorkVariables[index];
}
static void SetWorkVariable(MobjHandle handle, u32 index, as::Variable& value) {
    handle.get()->m_WorkVariables[index].setVariable(value);
    as::Context::current()->done();
}
static bool CheckReaction(MobjHandle handle) {
    CheckHandle(handle);
    as::Context::current()->done();
    as::Context* reaction = handle->m_EndContext.get();
    return reaction != nullptr && reaction->m_State == as::Context::STATE_RUNNING;
}
static void WaitReaction(MobjHandle handle) {
    CheckHandle(handle);
    as::NativeResult result = as::NATIVE_DONE;
    as::Context* reaction = handle->m_EndContext.get();
    if (reaction != nullptr && reaction->m_State == as::Context::STATE_RUNNING) {
        result = as::NATIVE_SUSPEND;
    }
    as::Context::current()->end(result);
}
static void PermitReaction(MobjHandle handle) {
    CheckHandle(handle);
    handle->m_ReactionPermitted = true;
    as::Context::current()->done();
}
static void DirectReaction(MobjHandle handle, s32 hit_place) {
    if (Mobj* mobj = handle.get()) {
        mobj->directReaction(hit_place, true);
        return;
    }
    as::Context::current()->done();
}
static void SwitchAction(MobjHandle handle, as::string action) {
    Mobj* mobj = handle.get();
    mobj->setSwitchAction(action.c_str());
    as::Context::current()->done();
}
static void resetSwitchAction(MobjHandle handle) {
    handle.get()->m_SwitchAction.clear();
    as::Context::current()->done();
}
static void Delete(MobjHandle handle, bool direct) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Model->m_Visible = false;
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
static bool IsNearHide(wld::fld::mobj::MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        return mobj->m_Model->getObj()->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
    }
    as::Context::current()->done();
    return false;
}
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
HIDDEN void SetReserveScriptFunc(wld::fld::mobj::MobjHandle, s32, as::string);
HIDDEN as::string GetReserveScriptFunc(wld::fld::mobj::MobjHandle, s32);
static void SetResult(MobjHandle handle, bool result) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Works[0]->refBool() = result;
    }
    as::Context::current()->done();
}
static void SetResult(MobjHandle handle, s32 result) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_Works[0]->setInt(result);
    }
    as::Context::current()->done();
}
static void EnableShapeHitMaskParty(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_HitShape->setCollideMask(HIT_MASK_PARTY);
    }
    as::Context::current()->done();
}
static void EnableShapeHitMaskPlayerOnly(MobjHandle handle) {
    if (Mobj* mobj = handle.get()) {
        mobj->m_HitShape->setCollideMask(HIT_MASK_PLAYER_ONLY);
    }
    as::Context::current()->done();
}
HIDDEN void SetDisableAccessFromPartyAbility(bool);
HIDDEN bool FloorKururin_Check(wld::fld::mobj::MobjHandle);
HIDDEN void SetMultimapTexture(wld::fld::mobj::MobjHandle, const as::string&);
HIDDEN void SetMultimapTextureDirect(wld::fld::mobj::MobjHandle, const as::string&, const as::string&);
static void SetVisibilityAnimToScaleFlag(MobjHandle handle, bool enable) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_Model->getObj()->m_VisibilityAnimToScale = enable;
    }
}
static void SetKouraHitReaction(MobjHandle handle, bool enable) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_KouraHitReaction = enable;
    }
}
static bool IsKouraHitReaction(MobjHandle handle) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        return mobj->m_KouraHitReaction;
    }
    return false;
}
HIDDEN bool IsHoveChuchurinaItem(wld::fld::mobj::MobjHandle);
static void SetReactionNoCheckPlayer(MobjHandle handle, bool v) {
    as::Context::current()->done();
    if (Mobj* mobj = handle.get()) {
        mobj->m_ReactionNoCheckPlayer = v;
    }
}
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
