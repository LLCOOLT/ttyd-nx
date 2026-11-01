// The script namespace `chr`: moving characters (speeds, positions, jumps, rotations).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE f32 GetMoveSpeed(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_MoveSpeed;
}

NATIVE void SetMoveSpeed(ChrHandle handle, f32 spd) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_MoveSpeed = spd;
}

NATIVE f32 GetAccelSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_AccelSpeed;
}

NATIVE void SetAccelSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_AccelSpeed = spd;
}

NATIVE math::Vec3 GetVelocity(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_Velocity;
}

NATIVE void SetVelocity(ChrHandle handle, const math::Vec3& v) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_Velocity.set_x(v.get_x());
    chr->m_Velocity.set_y(v.get_y());
    chr->m_Velocity.set_z(v.get_z());
}

NATIVE f32 GetRunSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_RunSpeed;
}

NATIVE void SetRunSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_RunSpeed = spd;
}
