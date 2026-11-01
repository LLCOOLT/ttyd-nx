// The script namespace `chr`: a character's direction, rotation, pera type and chasing.

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE void DisableBackFace(ChrHandle handle) {
    handle->disableBackFace();
    as::Context::current()->done();
}

NATIVE void EnableBackFace(ChrHandle handle) {
    handle->enableBackFace();
    as::Context::current()->done();
}

NATIVE f32 GetDir(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Dir;
}

NATIVE void EnableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = false;
    as::Context::current()->done();
}

NATIVE void DisableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = true;
    as::Context::current()->done();
}

NATIVE math::Vec3 GetRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot;
}

NATIVE f32 GetRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_y();
}

NATIVE f32 GetRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_z();
}

NATIVE void SetRotX(ChrHandle handle, f32 x) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_x(x);
    chr->updateAttached();
    as::Context::current()->done();
}

NATIVE void SetRotY(ChrHandle handle, f32 y) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_y(y);
    chr->updateAttached();
    as::Context::current()->done();
}

NATIVE void SetRotZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_z(z);
    chr->updateAttached();
    as::Context::current()->done();
}

NATIVE math::Vec3 GetRotCenter(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RotCenter;
}

NATIVE void SetRotOrder(ChrHandle handle, s32 order) {
    handle->m_RotOrder = order;
    as::Context::current()->done();
}

NATIVE math::Vec3 Get2ndRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot;
}

NATIVE f32 Get2ndRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_y();
}

NATIVE f32 Get2ndRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_z();
}

NATIVE void Set2ndRotX(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_x(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

NATIVE void Set2ndRotY(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_y(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

NATIVE void Set2ndRotZ(ChrHandle handle, f32 deg) {
    Chr* chr = handle.get();
    chr->m_2ndRot.set_z(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

NATIVE void SetRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_Rot.set_x(x);
    as::Context::current()->done();
}

NATIVE void SetRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_Rot.set_y(y);
    as::Context::current()->done();
}

NATIVE void SetRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_Rot.set_z(z);
    as::Context::current()->done();
}

NATIVE void Set2ndRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_2ndRot.set_x(x);
    as::Context::current()->done();
}

NATIVE void Set2ndRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_2ndRot.set_y(y);
    as::Context::current()->done();
}

NATIVE void Set2ndRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_2ndRot.set_z(z);
    as::Context::current()->done();
}

NATIVE bool IsConvertPeraDir(s32 check_pera_type) {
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

NATIVE void SetImageFlip(ChrHandle handle, bool flip) {
    handle->setImageFlip(flip);
    as::Context::current()->done();
}
