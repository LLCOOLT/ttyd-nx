// The script namespace `mobj`: map objects (entry, colours, positions, item locators, checks).

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "wld/fld/mobj/mobj.h"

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

static math::Vec3 GetItemLct(MobjHandle handle, s32 index) {
    as::Context::current()->done();
    return handle->getItemLct(index);
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN MobjHandle Entry(const as::string&, const as::string&, const math::Vec3&, const math::Vec3&);
HIDDEN void SetColor(MobjHandle, s32);
HIDDEN void SetUniqueColor(MobjHandle, as::string);
HIDDEN math::Vec3 GetOriginalPos(MobjHandle);
HIDDEN void SetOriginalPos(MobjHandle, math::Vec3);
HIDDEN void SetReactionPlayable(MobjHandle, bool);
HIDDEN void LockHole(MobjHandle);
HIDDEN bool CheckInRight(wld::fld::mobj::MobjHandle, wld::chr::ChrHandle);
HIDDEN bool CheckInFront(wld::fld::mobj::MobjHandle, wld::chr::ChrHandle);
HIDDEN bool CheckInFront(wld::fld::mobj::MobjHandle, math::Vec3);
HIDDEN void WaitIsReady(MobjHandle);
HIDDEN bool CheckFlag(MobjHandle);
HIDDEN void SetFlag(MobjHandle);
HIDDEN void ResetFlag(MobjHandle);
HIDDEN s32 CheckSwitch(MobjHandle);
HIDDEN void SetSwitch(MobjHandle, s32);
HIDDEN void ResetSwitch(MobjHandle);
HIDDEN bool IsNextSetOnceItem(MobjHandle);
HIDDEN bool IsDisposItemSet(MobjHandle);
HIDDEN s32 GetItemLctCount(MobjHandle);
HIDDEN as::string GetItemLctName(MobjHandle, s32);
HIDDEN bool CheckItemAppearLct(MobjHandle);
HIDDEN math::Vec3 GetItemAppearLct(MobjHandle);
HIDDEN as::string GetItemSetID(MobjHandle, s32);
HIDDEN void IncItemSetEntryCount(MobjHandle);
HIDDEN void ResetItemSetEntryCount(MobjHandle);
HIDDEN void SetItemDir(MobjHandle, f32, f32);
HIDDEN void SetItemSpd(MobjHandle, f32);
HIDDEN f32 GetItemDirMin(MobjHandle);
HIDDEN f32 GetItemDirMax(MobjHandle);
HIDDEN f32 GetItemSpd(MobjHandle);
HIDDEN as::Variable& GetWorkVariable(MobjHandle, s32);
HIDDEN void SetWorkVariable(MobjHandle, s32, as::Variable&);
HIDDEN bool CheckReaction(MobjHandle);
HIDDEN void WaitReaction(MobjHandle);
HIDDEN void PermitReaction(MobjHandle);
HIDDEN void DirectReaction(MobjHandle, s32);
HIDDEN void SwitchAction(MobjHandle, as::string);
HIDDEN void resetSwitchAction(MobjHandle);
HIDDEN void Delete(MobjHandle, bool);
HIDDEN bool IsNearHide(wld::fld::mobj::MobjHandle);
HIDDEN as::string GetCallBack(wld::fld::mobj::MobjHandle, s32);
HIDDEN void SetReserveScriptFunc(wld::fld::mobj::MobjHandle, s32, as::string);
HIDDEN as::string GetReserveScriptFunc(wld::fld::mobj::MobjHandle, s32);
HIDDEN void SetResult(wld::fld::mobj::MobjHandle, bool);
HIDDEN void SetResult(wld::fld::mobj::MobjHandle, s32);
HIDDEN void EnableShapeHitMaskParty(wld::fld::mobj::MobjHandle);
HIDDEN void EnableShapeHitMaskPlayerOnly(wld::fld::mobj::MobjHandle);
HIDDEN void SetDisableAccessFromPartyAbility(bool);
HIDDEN bool FloorKururin_Check(wld::fld::mobj::MobjHandle);
HIDDEN void SetMultimapTexture(wld::fld::mobj::MobjHandle, const as::string&);
HIDDEN void SetMultimapTextureDirect(wld::fld::mobj::MobjHandle, const as::string&, const as::string&);
HIDDEN void SetVisibilityAnimToScaleFlag(wld::fld::mobj::MobjHandle, bool);
HIDDEN void SetKouraHitReaction(wld::fld::mobj::MobjHandle, bool);
HIDDEN bool IsKouraHitReaction(wld::fld::mobj::MobjHandle);
HIDDEN bool IsHoveChuchurinaItem(wld::fld::mobj::MobjHandle);
HIDDEN void SetReactionNoCheckPlayer(wld::fld::mobj::MobjHandle, bool);
HIDDEN as::string GetFuncAction(wld::fld::mobj::MobjHandle);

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
