// The script namespace `chr`: a character's collision (hit size and offset, hit checks, the map
// under and beside it, water surfaces).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE f32 GetHitWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitWidth;
}

NATIVE f32 GetHitHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitHeight;
}

NATIVE f32 GetHitDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitDepth;
}

NATIVE void SetHitSize(ChrHandle handle, math::Vec3 v) {
    handle->setHitSize(v);
    as::Context::current()->done();
}

NATIVE void SetHitCorrect(ChrHandle handle, s32 correct) {
    handle->m_HitCorrect = correct;
    as::Context::current()->done();
}

NATIVE s32 GetHitCorrect(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitCorrect;
}

NATIVE void HitcheckFlgOn(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags |= flg;
    as::Context::current()->done();
}

NATIVE void HitcheckFlgOff(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags &= ~flg;
    as::Context::current()->done();
}

NATIVE bool HitcheckFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_HitCheckFlags & flg) != 0;
}

NATIVE bool CheckHits(ChrHandle handle, s32 flag) {
    as::Context::current()->done();
    return (handle->m_HitResultFlags & flag) != 0;
}

NATIVE const math::Vec3& GetHitMapSideNormal(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSideNormal;
}

NATIVE const math::Vec3& GetHitMapSidePos(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSidePos;
}

NATIVE u32 GetHitMapSideMaterial(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapSideMaterial;
}

NATIVE u64 GetHitMapFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapFlag;
}

NATIVE u64 GetHitFootFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitFootFlag;
}

NATIVE math::Vec3 GetHitOffsetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos;
}

NATIVE f32 GetHitOffsetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_x();
}

NATIVE f32 GetHitOffsetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_y();
}

NATIVE f32 GetHitOffsetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_z();
}

NATIVE void SetHitMoveReaction(ChrHandle handle, s32 flag) {
    handle->m_HitMoveReaction = flag;
    as::Context::current()->done();
}

NATIVE void EnableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = true;
    chr->setCheckToHitMap(true);
    as::Context::current()->done();
}

NATIVE void DisableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = false;
    chr->setCheckToHitMap(false);
    as::Context::current()->done();
}

NATIVE void OverrideMaterialSet(ChrHandle handle) {
    handle->m_OverrideMaterialSet = true;
    as::Context::current()->done();
}

NATIVE void SetCheckMapWaterSurface(ChrHandle handle, bool enable) {
    handle->setCheckMapWaterSurface(enable);
    as::Context::current()->done();
}

NATIVE void SetCheckMapAdhere(ChrHandle handle, bool enable) {
    handle->setCheckMapAdhere(enable);
    as::Context::current()->done();
}

NATIVE f32 GetSurfaceHeight(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceHeight;
}

NATIVE bool IsInWaterSurface_Water(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER;
}

NATIVE bool IsInWaterSurface_WaterSorp(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER_SORP;
}

NATIVE void ForceHitMapFoot(ChrHandle handle) {
    handle->forceHitMapFoot(false);
    as::Context::current()->done();
}
