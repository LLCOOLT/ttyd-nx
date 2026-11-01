// The script namespace `chr`: a character's direction, rotation, pera type and chasing.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

static void DisableBackFace(ChrHandle handle) {
    handle->disableBackFace();
    as::Context::current()->done();
}

static void EnableBackFace(ChrHandle handle) {
    handle->enableBackFace();
    as::Context::current()->done();
}

static f32 GetDir(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Dir;
}

static void EnableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = false;
    as::Context::current()->done();
}

static void DisableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = true;
    as::Context::current()->done();
}

static math::Vec3 GetRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot;
}

static f32 GetRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_y();
}

static f32 GetRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_z();
}

static void SetRotX(ChrHandle handle, f32 x) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_x(x);
    chr->updateAttached();
    as::Context::current()->done();
}

static void SetRotY(ChrHandle handle, f32 y) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_y(y);
    chr->updateAttached();
    as::Context::current()->done();
}

static void SetRotZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_z(z);
    chr->updateAttached();
    as::Context::current()->done();
}

static math::Vec3 GetRotCenter(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RotCenter;
}

static void SetRotOrder(ChrHandle handle, s32 order) {
    handle->m_RotOrder = order;
    as::Context::current()->done();
}

static math::Vec3 Get2ndRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot;
}

static f32 Get2ndRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_y();
}

static f32 Get2ndRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_z();
}

static void Set2ndRotX(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_x(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

static void Set2ndRotY(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_y(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

static void Set2ndRotZ(ChrHandle handle, f32 deg) {
    Chr* chr = handle.get();
    chr->m_2ndRot.set_z(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

static void SetRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_Rot.set_x(x);
    as::Context::current()->done();
}

static void SetRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_Rot.set_y(y);
    as::Context::current()->done();
}

static void SetRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_Rot.set_z(z);
    as::Context::current()->done();
}

static void Set2ndRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_2ndRot.set_x(x);
    as::Context::current()->done();
}

static void Set2ndRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_2ndRot.set_y(y);
    as::Context::current()->done();
}

static void Set2ndRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_2ndRot.set_z(z);
    as::Context::current()->done();
}

static bool IsConvertPeraDir(s32 check_pera_type) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        return true;
    default:
        return false;
    }
}

static void SetImageFlip(ChrHandle handle, bool flip) {
    handle->setImageFlip(flip);
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void Rot(ChrHandle, f32, bool);
HIDDEN void FixPeraDir(ChrHandle, bool, bool);
HIDDEN bool IsFixPeraDir(ChrHandle);
HIDDEN void FixFrontDir(ChrHandle, f32);
HIDDEN void UnfixFrontDir(ChrHandle);
HIDDEN void FaceFront(ChrHandle);
HIDDEN void FaceBack(ChrHandle);
HIDDEN void FlipLeft(ChrHandle);
HIDDEN void FlipRight(ChrHandle);
HIDDEN void SetFlat(ChrHandle, bool);
HIDDEN void Look(ChrHandle, s32, bool);
HIDDEN void LookSetMayaRotY(ChrHandle, const f32, s32, bool);
HIDDEN void LookToAround(ChrHandle, const math::Vec3&, bool);
HIDDEN void LookToAround(ChrHandle, ChrHandle, bool);
HIDDEN void LookTo(ChrHandle, const math::Vec3&, bool);
HIDDEN void LookTo(ChrHandle, ChrHandle, bool);
HIDDEN void LookToByCamDir(ChrHandle, ChrHandle, bool);
HIDDEN void LockLook(ChrHandle, ChrHandle);
HIDDEN void LockLook(ChrHandle, const math::Vec3&);
HIDDEN void UnlockLook(ChrHandle);
HIDDEN bool CheckLookFront(ChrHandle);
HIDDEN bool CheckLookLeft(ChrHandle);
HIDDEN bool IsDoingPeraFlip(ChrHandle);
HIDDEN math::Vec3 GetDirVec(ChrHandle);
HIDDEN void SetDir(ChrHandle, f32, bool);
HIDDEN f32 GetRotX(ChrHandle);
HIDDEN void SetRot(ChrHandle, math::Vec3&);
HIDDEN void SetRotCenter(ChrHandle, math::Vec3);
HIDDEN f32 Get2ndRotX(ChrHandle);
HIDDEN void Set2ndRot(ChrHandle, math::Vec3&);
HIDDEN void SetRot_Fast(ChrHandle, const math::Vec3&);
HIDDEN void Set2ndRot_Fast(ChrHandle, const math::Vec3&);
HIDDEN math::Vec3 CalcRotVec(ChrHandle, math::Vec3&);
HIDDEN void WaitPeraEnd(ChrHandle);
HIDDEN void FinishPera(ChrHandle);
HIDDEN s32 GetPeraType(ChrHandle);
HIDDEN void SetPeraType(ChrHandle, s32);
HIDDEN bool IsConvertPeraRotY(s32);
HIDDEN bool RotYConvertPeraDir(f32, s32, float &dir);
HIDDEN bool DirConvertPeraRotY(f32, s32, float &rot_y);
HIDDEN bool ChrConvertPeraDir(ChrHandle, s32, float &dir);
HIDDEN bool ChrConvertPeraRotY(ChrHandle, s32, float &rot_y);
HIDDEN void SetUseFootNormal(ChrHandle, bool);
HIDDEN void SpinYFrame(ChrHandle, f32, f32, s32);
HIDDEN void SpinLandMSec(ChrHandle, f32, f32, const math::Vec3&, const math::Vec3&, s32, f32);
HIDDEN void SpinLandFrame(ChrHandle, f32, f32, const math::Vec3&, const math::Vec3&, s32, f32);
HIDDEN void SetCorrectAngleMax(ChrHandle, f32);
HIDDEN void Chase(ChrHandle, ChrHandle);
HIDDEN void ChaseForward(ChrHandle, ChrHandle, f32, f32);
HIDDEN void ChaseHeight(ChrHandle, ChrHandle, f32);
HIDDEN void ChaseLoopInit(ChrHandle);
HIDDEN bool ChaseLoop(ChrHandle, ChrHandle);
HIDDEN void RunAway(ChrHandle, ChrHandle, s32, s32);
HIDDEN void ForceFrontDir(ChrHandle);

static as::RegisterGlobalFunction s_Rot("chr", asFUNCTION(Rot), "void Rot(Handle handle, float rot, bool direct=false)");
static as::RegisterGlobalFunction s_FixPeraDir("chr", asFUNCTION(FixPeraDir), "void FixPeraDir(Handle handle, bool is_fix, bool reset_internal_dir=false)");
static as::RegisterGlobalFunction s_IsFixPeraDir("chr", asFUNCTION(IsFixPeraDir), "bool IsFixPeraDir(Handle handle)");
static as::RegisterGlobalFunction s_FixFrontDir("chr", asFUNCTION(FixFrontDir), "void FixFrontDir(Handle handle, float dir)");
static as::RegisterGlobalFunction s_UnfixFrontDir("chr", asFUNCTION(UnfixFrontDir), "void UnfixFrontDir(Handle handle)");
static as::RegisterGlobalFunction s_FaceFront("chr", asFUNCTION(FaceFront), "void FaceFront(Handle handle)");
static as::RegisterGlobalFunction s_FaceBack("chr", asFUNCTION(FaceBack), "void FaceBack(Handle handle)");
static as::RegisterGlobalFunction s_FlipLeft("chr", asFUNCTION(FlipLeft), "void FlipLeft(Handle handle)");
static as::RegisterGlobalFunction s_FlipRight("chr", asFUNCTION(FlipRight), "void FlipRight(Handle handle)");
static as::RegisterGlobalFunction s_SetFlat("chr", asFUNCTION(SetFlat), "void SetFlat(Handle handle, bool flat)");
static as::RegisterGlobalFunction s_Look("chr", asFUNCTION(Look), "void Look(Handle handle, int dir, bool direct=false)");
static as::RegisterGlobalFunction s_LookSetMayaRotY("chr", asFUNCTION(LookSetMayaRotY), "void LookSetMayaRotY(Handle handle, const float mayaRotY, int dir, bool direct=false)");
static as::RegisterGlobalFunction s_LookToAround("chr", asFUNCTIONPR(LookToAround, (ChrHandle, const math::Vec3&, bool), void), "void LookToAround(Handle handle, const math::Vec3& target_pos, bool direct = false)");
static as::RegisterGlobalFunction s_LookToAround2("chr", asFUNCTIONPR(LookToAround, (ChrHandle, ChrHandle, bool), void), "void LookToAround(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LookTo("chr", asFUNCTIONPR(LookTo, (ChrHandle, const math::Vec3&, bool), void), "void LookTo(Handle handle, const math::Vec3& target_pos, bool direct = false)");
static as::RegisterGlobalFunction s_LookTo2("chr", asFUNCTIONPR(LookTo, (ChrHandle, ChrHandle, bool), void), "void LookTo(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LookToByCamDir("chr", asFUNCTION(LookToByCamDir), "void LookToByCamDir(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LockLook("chr", asFUNCTIONPR(LockLook, (ChrHandle, ChrHandle), void), "void LockLook(Handle handle, Handle target)");
static as::RegisterGlobalFunction s_LockLook2("chr", asFUNCTIONPR(LockLook, (ChrHandle, const math::Vec3&), void), "void LockLook(Handle handle, const math::Vec3& target_pos)");
static as::RegisterGlobalFunction s_UnlockLook("chr", asFUNCTION(UnlockLook), "void UnlockLook(Handle handle)");
static as::RegisterGlobalFunction s_CheckLookFront("chr", asFUNCTION(CheckLookFront), "bool CheckLookFront(Handle handle)");
static as::RegisterGlobalFunction s_CheckLookLeft("chr", asFUNCTION(CheckLookLeft), "bool CheckLookLeft(Handle handle)");
static as::RegisterGlobalFunction s_IsDoingPeraFlip("chr", asFUNCTION(IsDoingPeraFlip), "bool IsDoingPeraFlip(Handle handle)");
static as::RegisterGlobalFunction s_DisableBackFace("chr", asFUNCTION(DisableBackFace), "void DisableBackFace(Handle handle)");
static as::RegisterGlobalFunction s_EnableBackFace("chr", asFUNCTION(EnableBackFace), "void EnableBackFace(Handle handle)");
static as::RegisterGlobalFunction s_GetDir("chr", asFUNCTION(GetDir), "float GetDir(Handle handle)");
static as::RegisterGlobalFunction s_GetDirVec("chr", asFUNCTION(GetDirVec), "math::Vec3 GetDirVec(Handle handle)");
static as::RegisterGlobalFunction s_SetDir("chr", asFUNCTION(SetDir), "void SetDir (Handle handle, f32 dir, bool direct = false)");
static as::RegisterGlobalFunction s_EnableSetDir("chr", asFUNCTION(EnableSetDir), "void EnableSetDir (Handle handle)");
static as::RegisterGlobalFunction s_DisableSetDir("chr", asFUNCTION(DisableSetDir), "void DisableSetDir (Handle handle)");
static as::RegisterGlobalFunction s_GetRot("chr", asFUNCTION(GetRot), "math::Vec3 GetRot(Handle handle)");
static as::RegisterGlobalFunction s_GetRotX("chr", asFUNCTION(GetRotX), "as_f32 GetRotX(Handle handle)");
static as::RegisterGlobalFunction s_GetRotY("chr", asFUNCTION(GetRotY), "as_f32 GetRotY(Handle handle)");
static as::RegisterGlobalFunction s_GetRotZ("chr", asFUNCTION(GetRotZ), "as_f32 GetRotZ(Handle handle)");
static as::RegisterGlobalFunction s_SetRot("chr", asFUNCTION(SetRot), "void SetRot(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_SetRotX("chr", asFUNCTION(SetRotX), "void SetRotX(Handle handle, as_f32 x)");
static as::RegisterGlobalFunction s_SetRotY("chr", asFUNCTION(SetRotY), "void SetRotY(Handle handle, as_f32 y)");
static as::RegisterGlobalFunction s_SetRotZ("chr", asFUNCTION(SetRotZ), "void SetRotZ(Handle handle, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotCenter("chr", asFUNCTION(GetRotCenter), "math::Vec3 GetRotCenter(Handle handle)");
static as::RegisterGlobalFunction s_SetRotCenter("chr", asFUNCTION(SetRotCenter), "void SetRotCenter(Handle handle, math::Vec3 pos)");
static as::RegisterGlobalFunction s_SetRotOrder("chr", asFUNCTION(SetRotOrder), "void SetRotOrder(Handle handle, s32 order)");
static as::RegisterGlobalFunction s_Get2ndRot("chr", asFUNCTION(Get2ndRot), "math::Vec3 Get2ndRot(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotX("chr", asFUNCTION(Get2ndRotX), "as_f32 Get2ndRotX(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotY("chr", asFUNCTION(Get2ndRotY), "as_f32 Get2ndRotY(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotZ("chr", asFUNCTION(Get2ndRotZ), "as_f32 Get2ndRotZ(Handle handle)");
static as::RegisterGlobalFunction s_Set2ndRot("chr", asFUNCTION(Set2ndRot), "void Set2ndRot(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_Set2ndRotX("chr", asFUNCTION(Set2ndRotX), "void Set2ndRotX(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_Set2ndRotY("chr", asFUNCTION(Set2ndRotY), "void Set2ndRotY(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_Set2ndRotZ("chr", asFUNCTION(Set2ndRotZ), "void Set2ndRotZ(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_SetRot_Fast("chr", asFUNCTION(SetRot_Fast), "void SetRot_Fast(Handle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetRotX_Fast("chr", asFUNCTION(SetRotX_Fast), "void SetRotX_Fast(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_SetRotY_Fast("chr", asFUNCTION(SetRotY_Fast), "void SetRotY_Fast(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_SetRotZ_Fast("chr", asFUNCTION(SetRotZ_Fast), "void SetRotZ_Fast(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_Set2ndRot_Fast("chr", asFUNCTION(Set2ndRot_Fast), "void Set2ndRot_Fast(Handle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_Set2ndRotX_Fast("chr", asFUNCTION(Set2ndRotX_Fast), "void Set2ndRotX_Fast(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_Set2ndRotY_Fast("chr", asFUNCTION(Set2ndRotY_Fast), "void Set2ndRotY_Fast(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_Set2ndRotZ_Fast("chr", asFUNCTION(Set2ndRotZ_Fast), "void Set2ndRotZ_Fast(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_CalcRotVec("chr", asFUNCTION(CalcRotVec), "math::Vec3 CalcRotVec(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_WaitPeraEnd("chr", asFUNCTION(WaitPeraEnd), "void WaitPeraEnd(Handle handle)");
static as::RegisterGlobalFunction s_FinishPera("chr", asFUNCTION(FinishPera), "void FinishPera(Handle handle)");
static as::RegisterGlobalFunction s_GetPeraType("chr", asFUNCTION(GetPeraType), "int GetPeraType(Handle handle)");
static as::RegisterGlobalFunction s_SetPeraType("chr", asFUNCTION(SetPeraType), "void SetPeraType(Handle handle, int set_pera_type)");
static as::RegisterGlobalFunction s_IsConvertPeraDir("chr", asFUNCTION(IsConvertPeraDir), "bool IsConvertPeraDir(int check_pera_type)");
static as::RegisterGlobalFunction s_IsConvertPeraRotY("chr", asFUNCTION(IsConvertPeraRotY), "bool IsConvertPeraRotY(int check_pera_type)");
static as::RegisterGlobalFunction s_RotYConvertPeraDir("chr", asFUNCTION(RotYConvertPeraDir), "bool RotYConvertPeraDir(float input_dir, int check_pera_type, float &dir)");
static as::RegisterGlobalFunction s_DirConvertPeraRotY("chr", asFUNCTION(DirConvertPeraRotY), "bool DirConvertPeraRotY(float input_dir, int check_pera_type, float &rot_y)");
static as::RegisterGlobalFunction s_ChrConvertPeraDir("chr", asFUNCTION(ChrConvertPeraDir), "bool ChrConvertPeraDir(Handle handle, int check_pera_type, float &dir)");
static as::RegisterGlobalFunction s_ChrConvertPeraRotY("chr", asFUNCTION(ChrConvertPeraRotY), "bool ChrConvertPeraRotY(Handle handle, int check_pera_type, float &rot_y)");
static as::RegisterGlobalFunction s_SetImageFlip("chr", asFUNCTION(SetImageFlip), "void SetImageFlip(Handle handle, bool flip)");
static as::RegisterGlobalFunction s_SetUseFootNormal("chr", asFUNCTION(SetUseFootNormal), "void SetUseFootNormal(Handle handle, bool use)");
static as::RegisterGlobalFunction s_SpinYFrame("chr", asFUNCTION(SpinYFrame), "void SpinYFrame(Handle handle, float spin, float frame, int type=math::MOVE_TYPE_LINEAR)");
static as::RegisterGlobalFunction s_SpinLandMSec("chr", asFUNCTION(SpinLandMSec), "void SpinLandMSec(Handle handle, float spin_num, float spin_msec, const math::Vec3& dest_pos, const math::Vec3& dest_up_pos=math::Vec3Static::Zero(), int interp_type=math::MOVE_TYPE_DECEL, f32 interp_pow=1.0f)");
static as::RegisterGlobalFunction s_SpinLandFrame("chr", asFUNCTION(SpinLandFrame), "void SpinLandFrame(Handle handle, float spin_num, float spin_frame, const math::Vec3& dest_pos, const math::Vec3& dest_up_pos=math::Vec3Static::Zero(), int interp_type=math::MOVE_TYPE_DECEL, f32 interp_pow=1.0f)");
static as::RegisterGlobalFunction s_SetCorrectAngleMax("chr", asFUNCTION(SetCorrectAngleMax), "void SetCorrectAngleMax(Handle handle, float angle_max)");
static as::RegisterGlobalFunction s_Chase("chr", asFUNCTION(Chase), "void Chase(Handle handle, Handle t_handle)");
static as::RegisterGlobalFunction s_ChaseForward("chr", asFUNCTION(ChaseForward), "void ChaseForward(Handle handle, Handle t_handle, f32 dist, f32 range)");
static as::RegisterGlobalFunction s_ChaseHeight("chr", asFUNCTION(ChaseHeight), "void ChaseHeight(Handle handle, Handle t_handle, f32 y_offset = 0.0f)");
static as::RegisterGlobalFunction s_ChaseLoopInit("chr", asFUNCTION(ChaseLoopInit), "void ChaseLoopInit(Handle handle)");
static as::RegisterGlobalFunction s_ChaseLoop("chr", asFUNCTION(ChaseLoop), "bool ChaseLoop(Handle handle, Handle t_handle)");
static as::RegisterGlobalFunction s_RunAway("chr", asFUNCTION(RunAway), "void RunAway(Handle handle, Handle t_handle, int interval_min, int interval_max)");
static as::RegisterGlobalFunction s_ForceFrontDir("chr", asFUNCTION(ForceFrontDir), "void ForceFrontDir(Handle handle)");
