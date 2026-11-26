// The script namespace `chr`: a character's direction, rotation, pera type and chasing.

#include <cmath>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: the unchecked lookup reading the serial first, as some natives' code does.
static Chr* LookupSerialFirst(const ChrHandle& handle) {
    u64 serial = handle.m_Serial;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[handle.m_Index];
    Chr* chr = static_cast<Chr*>(slot.object);
    return slot.serial == serial ? chr : nullptr;
}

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
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Rot.set_x(x);
    chr->updateAttached();
    as::Context::current()->done();
}

static void SetRotY(ChrHandle handle, f32 y) {
    Chr* chr = LookupSerialFirst(handle);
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

static bool IsFixPeraDir(ChrHandle handle) {
    as::Context::current()->done();
    return (handle->m_Direction.m_Flags & wld::chr::DIRECTION_FIX_PERA_DIR) != 0;
}

static void FlipLeft(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (chr->m_Direction.m_PeraType != wld::chr::PeraType_HaveBackModel) {
        chr->m_Direction.m_FlipDir = 1.0f;
    }
    as::Context::current()->done();
}

static void FlipRight(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (chr->m_Direction.m_PeraType != wld::chr::PeraType_HaveBackModel) {
        chr->m_Direction.m_FlipDir = -1.0f;
    }
    as::Context::current()->done();
}

static f32 GetRotX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_x();
}

static f32 Get2ndRotX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_x();
}

static s32 GetPeraType(ChrHandle handle) {
    s32 type = LookupSerialFirst(handle)->m_Direction.m_PeraType;
    as::Context::current()->done();
    return type;
}

static void SetPeraType(ChrHandle handle, s32 type) {
    handle.get()->m_Direction.setPeraType(type);
    as::Context::current()->done();
}

static void SetCorrectAngleMax(ChrHandle handle, f32 max) {
    handle->m_Direction.m_CorrectAngleMax = max;
    as::Context::current()->done();
}

static void SetRot(ChrHandle handle, math::Vec3& rot) {
    Chr* chr = handle.operator->();
    chr->m_Rot = rot;
    chr->updateAttached();
    as::Context::current()->done();
}

static void SetRotCenter(ChrHandle handle, math::Vec3 center) {
    handle->m_RotCenter = center;
    as::Context::current()->done();
}

static void Set2ndRot(ChrHandle handle, math::Vec3& rot) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot = rot;
    chr->updateAttached();
    as::Context::current()->done();
}

static void SetRot_Fast(ChrHandle handle, const math::Vec3& rot) {
    handle->m_Rot = rot;
    as::Context::current()->done();
}

static void Set2ndRot_Fast(ChrHandle handle, const math::Vec3& rot) {
    handle->m_2ndRot = rot;
    as::Context::current()->done();
}

static math::Vec3 GetDirVec(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->getDirVec();
}

// FAKE: natives not decompiled yet, declared for their registration records.
static void Rot(ChrHandle handle, f32 rot, bool direct) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Dir = wld::chr::WrapDeg(chr->m_Dir + rot);
    s32 type = chr->m_Direction.m_PeraType;
    if (type == wld::chr::PeraType_3D || type == wld::chr::PeraType_Nothing) {
        chr->m_Rot.set_y(wld::chr::WrapDeg(chr->m_Rot.get_y() + rot));
    }
    as::Context::current()->done();
}

HIDDEN void FixPeraDir(ChrHandle, bool, bool);

static void FixFrontDir(ChrHandle handle, f32 angle) {
    Chr* chr = handle.operator->();
    wld::chr::Direction& direction = chr->m_Direction;
    direction.m_FixFrontAngle = angle;
    s32 type = direction.m_PeraType;
    direction.setPeraType(wld::chr::PeraType_FixFront);
    direction.m_PrevPeraType = type;
    as::Context::current()->done();
}

static void UnfixFrontDir(ChrHandle handle) {
    Chr* chr = handle.get();
    chr->m_Direction.m_FixFrontAngle = 0.0f;
    if (chr->m_Direction.m_PeraType == wld::chr::PeraType_FixFront) {
        chr->m_Direction.setPeraType(chr->m_Direction.m_PrevPeraType);
    }
    as::Context::current()->done();
}
static void FaceFront(ChrHandle handle) {
    as::Context::current()->done();
}

static void FaceBack(ChrHandle handle) {
    as::Context::current()->done();
}

HIDDEN void SetFlat(ChrHandle, bool);
// FAKE: the core of Look and LookSetMayaRotY (0x71005a3160): turns the character to the direction
// `dir` (the rotation `mayaRotY` when `setMayaRotY`); not decompiled yet.
HIDDEN void LookCore(Chr* chr, f32 mayaRotY, s32 dir, bool flag, bool setMayaRotY);

static void Look(ChrHandle handle, s32 dir, bool flag) {
    if (handle.get() != nullptr) {
        LookCore(handle.get(), 0.0f, dir, flag, false);
    }
    as::Context::current()->done();
}

static void LookSetMayaRotY(ChrHandle handle, const f32 maya_rot_y, s32 dir, bool flag) {
    LookCore(handle.get(), maya_rot_y, dir, flag, true);
    as::Context::current()->done();
}
HIDDEN void LookToAround(ChrHandle, const math::Vec3&, bool);
HIDDEN void LookToAround(ChrHandle, ChrHandle, bool);
HIDDEN void LookTo(ChrHandle, const math::Vec3&, bool);
HIDDEN void LookTo(ChrHandle, ChrHandle, bool);
HIDDEN void LookToByCamDir(ChrHandle, ChrHandle, bool);
static void LockLook(ChrHandle handle, ChrHandle target) {
    Chr* chr = handle.operator->();
    ChrHandle lookTarget = target;
    chr->m_LockLook = true;
    chr->m_LockLookTarget.set(lookTarget.get());
    as::Context::current()->done();
}

static void LockLook(ChrHandle handle, const math::Vec3& target_pos) {
    Chr* chr = handle.operator->();
    chr->m_LockLook = true;
    chr->m_LockLookPos = target_pos;
    as::Context::current()->done();
}

static void UnlockLook(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_LockLook = false;
    chr->m_LockLookPos = math::Vec3Static::Zero();
    chr->m_LockLookTarget.reset();
    as::Context::current()->done();
}

HIDDEN bool CheckLookFront(ChrHandle);
HIDDEN bool CheckLookLeft(ChrHandle);
static bool IsDoingPeraFlip(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    wld::chr::PeraCalculator* pera = chr->m_Direction.m_Pera.get();
    if (pera != nullptr) {
        return pera->getFlipRate() != 0.0f;
    }
    return (chr->m_Direction.m_Flags & wld::chr::DIRECTION_PERA_FLIP) != 0;
}
static void SetDir(ChrHandle handle, f32 dir, bool direct) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Dir = dir;
    chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
    chr->applyDir(direct, false);
    as::Context::current()->done();
}

HIDDEN math::Vec3 CalcRotVec(ChrHandle, math::Vec3&);
static void WaitPeraEnd(ChrHandle handle) {
    Chr* chr = handle.get();
    if (chr != nullptr && !chr->m_Direction.isPeraEnd()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void FinishPera(ChrHandle handle) {
    Chr* chr = handle.get();
    wld::chr::Direction& direction = chr->m_Direction;
    if (direction.m_Pera != nullptr) {
        direction.m_Pera->finish();
    }
    direction.m_Angle = direction.m_TargetAngle;
    as::Context::current()->done();
}
// Only PeraType_Nothing: the listed types are cases of their own, which makes clang build an
// 11-entry bit table (the `tst #0x7ff`).
static bool IsConvertPeraRotY(s32 check_pera_type) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Nothing:
        return true;
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        return false;
    default:
        return false;
    }
}

static bool RotYConvertPeraDir(f32 input_dir, s32 check_pera_type, float& dir) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        dir = 0.0f + std::fmod(std::fmod(180.0f - input_dir, 360.0f) + 360.0f, 360.0f);
        return true;
    default:
        return false;
    }
}

static bool DirConvertPeraRotY(f32 input_dir, s32 check_pera_type, float& rot_y) {
    as::Context::current()->done();
    if (check_pera_type == wld::chr::PeraType_Nothing) {
        rot_y = 0.0f + std::fmod(std::fmod(180.0f - input_dir, 360.0f) + 360.0f, 360.0f);
    }
    return check_pera_type == wld::chr::PeraType_Nothing;
}
static bool HasPeraDir(s32 type) {
    switch (type) {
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

static bool ChrConvertPeraDir(ChrHandle handle, s32 check_pera_type, float& dir) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    s32 type = chr->m_Direction.m_PeraType;
    if (HasPeraDir(type)) {
        if (!HasPeraDir(check_pera_type)) {
            return false;
        }
        dir = chr->m_Dir;
        return true;
    }
    if (type == wld::chr::PeraType_Nothing && HasPeraDir(check_pera_type)) {
        dir = 0.0f + std::fmod(std::fmod(180.0f - (chr->m_Rot.get_y() + chr->m_2ndRot.get_y()), 360.0f) + 360.0f, 360.0f);
        return true;
    }
    return false;
}

static bool ChrConvertPeraRotY(ChrHandle handle, s32 check_pera_type, float& rot_y) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    s32 type = chr->m_Direction.m_PeraType;
    bool converted = false;
    switch (type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        if (check_pera_type == wld::chr::PeraType_Nothing) {
            rot_y = 0.0f + std::fmod(std::fmod(180.0f - chr->m_Dir, 360.0f) + 360.0f, 360.0f);
            converted = true;
        }
        break;
    case wld::chr::PeraType_Nothing:
        if (check_pera_type == wld::chr::PeraType_Nothing) {
            rot_y = 0.0f + std::fmod(std::fmod(chr->m_Rot.get_y() + chr->m_2ndRot.get_y(), 360.0f) + 360.0f, 360.0f);
            converted = true;
        }
        break;
    }
    return converted;
}

HIDDEN void SetUseFootNormal(ChrHandle, bool);
HIDDEN void SpinYFrame(ChrHandle, f32, f32, s32);
HIDDEN void SpinLandMSec(ChrHandle, f32, f32, const math::Vec3&, const math::Vec3&, s32, f32);
// FAKE (HIDDEN): the spin landing behind SpinLandMSec and SpinLandFrame, timed in frames; not
// decompiled yet.
HIDDEN void SpinLandCore(ChrHandle handle, f32 spin_num, f32 spin_frame, const math::Vec3& dest_pos,
                         const math::Vec3& dest_up_pos, s32 interp_type, f32 interp_pow);  // 0x71005a92f0

static void SpinLandFrame(ChrHandle handle, f32 spin_num, f32 spin_frame, const math::Vec3& dest_pos,
                          const math::Vec3& dest_up_pos, s32 interp_type, f32 interp_pow) {
    SpinLandCore(handle, spin_num, spin_frame, dest_pos, dest_up_pos, interp_type, interp_pow);
}
HIDDEN void Chase(ChrHandle, ChrHandle);
HIDDEN void ChaseForward(ChrHandle, ChrHandle, f32, f32);
HIDDEN void ChaseHeight(ChrHandle, ChrHandle, f32);
static void ChaseLoopInit(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (!chr->m_FixAnime) {
        // FAKE: the move speed read first, as main loads it.
        f32 speed = chr->m_MoveSpeed;
        chr->changeAnime(chr->m_RunSpeed <= speed ? "走り" : "歩き", 0.0f, 0, false, false);
    }
    // The script yields here: ChaseLoop runs from the next frame.
    as::Context::current()->end(as::NATIVE_SUSPEND);
}


// FAKE (HIDDEN): one frame of the chase behind ChaseLoop (moves `chr` toward `target`; true once it
// is reached); not decompiled yet.
HIDDEN bool ChaseLoopCore(Chr* chr, Chr* target);  // 0x71005ae190

static bool ChaseLoop(ChrHandle handle, ChrHandle t_handle) {
    bool reached = ChaseLoopCore(handle.get(), t_handle.get());
    // The script yields every frame of the chase.
    as::Context::current()->end(as::NATIVE_SUSPEND);
    return reached;
}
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
