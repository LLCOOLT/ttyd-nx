// The script namespace `chr`: a character's collision (hit size and offset, hit checks, the map
// under and beside it, water surfaces).

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

static f32 GetHitWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitWidth;
}

static f32 GetHitHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitHeight;
}

static f32 GetHitDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitDepth;
}

static void SetHitSize(ChrHandle handle, math::Vec3 v) {
    handle.unchecked()->setHitSize(v);
    as::Context::current()->done();
}

static void SetHitCorrect(ChrHandle handle, s32 correct) {
    handle->m_HitCorrect = correct;
    as::Context::current()->done();
}

static s32 GetHitCorrect(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitCorrect;
}

static void HitcheckFlgOn(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags |= flg;
    as::Context::current()->done();
}

static void HitcheckFlgOff(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags &= ~flg;
    as::Context::current()->done();
}

static bool HitcheckFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_HitCheckFlags & flg) != 0;
}

static bool CheckHits(ChrHandle handle, s32 flag) {
    as::Context::current()->done();
    return (handle->m_HitResultFlags & flag) != 0;
}

static const math::Vec3& GetHitMapSideNormal(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSideNormal;
}

static const math::Vec3& GetHitMapSidePos(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSidePos;
}

static u32 GetHitMapSideMaterial(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapSideMaterial;
}

static u64 GetHitMapFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapFlag;
}

static u64 GetHitFootFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitFootFlag;
}

static math::Vec3 GetHitOffsetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos;
}

static f32 GetHitOffsetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_x();
}

static f32 GetHitOffsetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_y();
}

static f32 GetHitOffsetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_z();
}

static void SetHitMoveReaction(ChrHandle handle, s32 flag) {
    handle->m_HitMoveReaction = flag;
    as::Context::current()->done();
}

static void EnableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = true;
    chr->setCheckToHitMap(true);
    as::Context::current()->done();
}

static void DisableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = false;
    chr->setCheckToHitMap(false);
    as::Context::current()->done();
}

static void OverrideMaterialSet(ChrHandle handle) {
    handle->m_OverrideMaterialSet = true;
    as::Context::current()->done();
}

static void SetCheckMapWaterSurface(ChrHandle handle, bool enable) {
    handle->setCheckMapWaterSurface(enable);
    as::Context::current()->done();
}

static void SetCheckMapAdhere(ChrHandle handle, bool enable) {
    handle->setCheckMapAdhere(enable);
    as::Context::current()->done();
}

static f32 GetSurfaceHeight(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceHeight;
}

static bool IsInWaterSurface_Water(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER;
}

static bool IsInWaterSurface_WaterSorp(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER_SORP;
}

static u32 GetFootCollisionMaterial(ChrHandle handle) {
    as::Context::current()->done();
    return handle.operator->()->getFootMaterial();
}

static bool IsInWaterSurface(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    if (!chr->m_SurfaceFound) {
        return false;
    }
    s32 material = chr->m_SurfaceMaterial;
    return material == wld::chr::SURFACE_WATER || material == wld::chr::SURFACE_WATER_SORP;
}

static math::Vec3 GetHitSize(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return math::Vec3(chr->m_HitWidth, chr->m_HitHeight, chr->m_HitDepth);
}

static void EnableHitShapeForPlayer(ChrHandle handle) {
    handle.unchecked()->m_HitShape->findPart(".")->setPlayerHit(true);
    as::Context::current()->done();
}

static void DisableHitShapeForPlayer(ChrHandle handle) {
    handle.unchecked()->m_HitShape->findPart(".")->setPlayerHit(false);
    as::Context::current()->done();
}

static void EnableStopHammer(ChrHandle handle) {
    Chr* chr = handle.unchecked();
    bool separate = chr->isSeparateHammerHit();
    wld::chr::HitShape* shape = chr->m_HitShape;
    shape->findPart(separate ? "hammerhit" : ".")->reaction |= wld::chr::PART_REACTION_STOP_HAMMER;
    as::Context::current()->done();
}

static void DisableStopHammer(ChrHandle handle) {
    Chr* chr = handle.unchecked();
    bool separate = chr->isSeparateHammerHit();
    wld::chr::HitShape* shape = chr->m_HitShape;
    shape->findPart(separate ? "hammerhit" : ".")->reaction &= ~wld::chr::PART_REACTION_STOP_HAMMER;
    as::Context::current()->done();
}

static void DisableChrPush(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape::Part* part = handle.unchecked()->m_HitShape->findPart(".");
    if (part->reactionActive) {
        part->reaction = 0;
    }
}

static bool IsDisableChrPush(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape::Part* part = handle.unchecked()->m_HitShape->findPart(".");
    return part->isPushDisabled();
}

static bool IsEnabledHit(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape* shape = handle->m_HitShape;
    return shape->isEnabled();
}

static void ForceHitMapFoot(ChrHandle handle) {
    handle.unchecked()->forceHitMapFoot(false);
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN bool CheckHitPlaceFlgs(ChrHandle, s32);
HIDDEN bool CheckHitPlaceFlgsAtoB(ChrHandle, ChrHandle, s32);
HIDDEN void SetHitShape(ChrHandle, s32);
HIDDEN f32 GetFloorHeight(f32, f32, f32, f32);
HIDDEN bool HitCheck(ChrHandle, ChrHandle);
HIDDEN void SetHitOffsetPos(ChrHandle, math::Vec3);
HIDDEN void EnableChrPush(ChrHandle);
HIDDEN bool IsInBranch(ChrHandle, as::string&, as::string&);
HIDDEN bool IsHitChrPlayer(ChrHandle);
HIDDEN ChrHandle GetHitChr(ChrHandle);

static as::RegisterGlobalFunction s_CheckHitPlaceFlgs("chr", asFUNCTION(CheckHitPlaceFlgs), "bool CheckHitPlaceFlgs(Handle handle, int hit_place)");
static as::RegisterGlobalFunction s_CheckHitPlaceFlgsAtoB("chr", asFUNCTION(CheckHitPlaceFlgsAtoB), "bool CheckHitPlaceFlgsAtoB(Handle handleA, Handle handleB, int hit_place)");
static as::RegisterGlobalFunction s_GetHitWidth("chr", asFUNCTION(GetHitWidth), "as_f32 GetHitWidth(Handle handle)");
static as::RegisterGlobalFunction s_GetHitHeight("chr", asFUNCTION(GetHitHeight), "as_f32 GetHitHeight(Handle handle)");
static as::RegisterGlobalFunction s_GetHitDepth("chr", asFUNCTION(GetHitDepth), "as_f32 GetHitDepth(Handle handle)");
static as::RegisterGlobalFunction s_GetHitSize("chr", asFUNCTION(GetHitSize), "math::Vec3 GetHitSize(Handle handle)");
static as::RegisterGlobalFunction s_SetHitSize("chr", asFUNCTION(SetHitSize), "void SetHitSize(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetHitShape("chr", asFUNCTION(SetHitShape), "void SetHitShape(Handle handle, int shape)");
static as::RegisterGlobalFunction s_SetHitCorrect("chr", asFUNCTION(SetHitCorrect), "void SetHitCorrect(Handle handle, int correct)");
static as::RegisterGlobalFunction s_GetHitCorrect("chr", asFUNCTION(GetHitCorrect), "int GetHitCorrect(Handle handle)");
static as::RegisterGlobalFunction s_GetFloorHeight("chr", asFUNCTION(GetFloorHeight), "f32 GetFloorHeight(f32 x, f32 y, f32 z, f32 dist)");
static as::RegisterGlobalFunction s_HitcheckFlgOn("chr", asFUNCTION(HitcheckFlgOn), "void HitcheckFlgOn(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitcheckFlgOff("chr", asFUNCTION(HitcheckFlgOff), "void HitcheckFlgOff(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitcheckFlgCheck("chr", asFUNCTION(HitcheckFlgCheck), "bool HitcheckFlgCheck(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitCheck("chr", asFUNCTION(HitCheck), "bool HitCheck(Handle handle1, Handle handle2 )");
static as::RegisterGlobalFunction s_CheckHits("chr", asFUNCTION(CheckHits), "bool CheckHits(Handle handle, int flag)");
static as::RegisterGlobalFunction s_GetHitMapSideNormal("chr", asFUNCTION(GetHitMapSideNormal), "const math::Vec3& GetHitMapSideNormal(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapSidePos("chr", asFUNCTION(GetHitMapSidePos), "const math::Vec3& GetHitMapSidePos(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapSideMaterial("chr", asFUNCTION(GetHitMapSideMaterial), "as_u32 GetHitMapSideMaterial(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapFlag("chr", asFUNCTION(GetHitMapFlag), "u64 GetHitMapFlag(Handle handle)");
static as::RegisterGlobalFunction s_GetHitFootFlag("chr", asFUNCTION(GetHitFootFlag), "u64 GetHitFootFlag(Handle handle)");
static as::RegisterGlobalFunction s_GetFootCollisionMaterial("chr", asFUNCTION(GetFootCollisionMaterial), "as_u32 GetFootCollisionMaterial(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPos("chr", asFUNCTION(GetHitOffsetPos), "math::Vec3 GetHitOffsetPos(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosX("chr", asFUNCTION(GetHitOffsetPosX), "as_f32 GetHitOffsetPosX(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosY("chr", asFUNCTION(GetHitOffsetPosY), "as_f32 GetHitOffsetPosY(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosZ("chr", asFUNCTION(GetHitOffsetPosZ), "as_f32 GetHitOffsetPosZ(Handle handle)");
static as::RegisterGlobalFunction s_SetHitOffsetPos("chr", asFUNCTION(SetHitOffsetPos), "void SetHitOffsetPos(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetHitMoveReaction("chr", asFUNCTION(SetHitMoveReaction), "void SetHitMoveReaction(Handle handle, int flag)");
static as::RegisterGlobalFunction s_EnableHitShapeForPlayer("chr", asFUNCTION(EnableHitShapeForPlayer), "void EnableHitShapeForPlayer( Handle handle )");
static as::RegisterGlobalFunction s_DisableHitShapeForPlayer("chr", asFUNCTION(DisableHitShapeForPlayer), "void DisableHitShapeForPlayer( Handle handle )");
static as::RegisterGlobalFunction s_EnableStopHammer("chr", asFUNCTION(EnableStopHammer), "void EnableStopHammer( Handle handle )");
static as::RegisterGlobalFunction s_DisableStopHammer("chr", asFUNCTION(DisableStopHammer), "void DisableStopHammer( Handle handle )");
static as::RegisterGlobalFunction s_DisableChrPush("chr", asFUNCTION(DisableChrPush), "void DisableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_EnableChrPush("chr", asFUNCTION(EnableChrPush), "void EnableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_IsDisableChrPush("chr", asFUNCTION(IsDisableChrPush), "bool IsDisableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_IsEnabledHit("chr", asFUNCTION(IsEnabledHit), "bool IsEnabledHit(Handle handle)");
static as::RegisterGlobalFunction s_EnableHit("chr", asFUNCTION(EnableHit), "void EnableHit(Handle handle)");
static as::RegisterGlobalFunction s_DisableHit("chr", asFUNCTION(DisableHit), "void DisableHit(Handle handle)");
static as::RegisterGlobalFunction s_IsInBranch("chr", asFUNCTION(IsInBranch), "bool IsInBranch(Handle handle, string& branch_node, string& check_node)");
static as::RegisterGlobalFunction s_OverrideMaterialSet("chr", asFUNCTION(OverrideMaterialSet), "void OverrideMaterialSet(Handle handle)");
static as::RegisterGlobalFunction s_SetCheckMapWaterSurface("chr", asFUNCTION(SetCheckMapWaterSurface), "void SetCheckMapWaterSurface(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckMapAdhere("chr", asFUNCTION(SetCheckMapAdhere), "void SetCheckMapAdhere(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_IsInWaterSurface("chr", asFUNCTION(IsInWaterSurface), "bool IsInWaterSurface(Handle handle)");
static as::RegisterGlobalFunction s_GetSurfaceHeight("chr", asFUNCTION(GetSurfaceHeight), "float GetSurfaceHeight(Handle handle)");
static as::RegisterGlobalFunction s_IsInWaterSurface_Water("chr", asFUNCTION(IsInWaterSurface_Water), "bool IsInWaterSurface_Water(Handle handle)");
static as::RegisterGlobalFunction s_IsInWaterSurface_WaterSorp("chr", asFUNCTION(IsInWaterSurface_WaterSorp), "bool IsInWaterSurface_WaterSorp(Handle handle)");
static as::RegisterGlobalFunction s_IsHitChrPlayer("chr", asFUNCTION(IsHitChrPlayer), "bool IsHitChrPlayer(Handle handle)");
static as::RegisterGlobalFunction s_GetHitChr("chr", asFUNCTION(GetHitChr), "Handle GetHitChr(Handle handle)");
static as::RegisterGlobalFunction s_ForceHitMapFoot("chr", asFUNCTION(ForceHitMapFoot), "void ForceHitMapFoot(Handle handle)");
