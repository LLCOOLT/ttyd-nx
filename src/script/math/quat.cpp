// The script value type math::Quat: its natives and registration.

#define SCRIPT_MATH_QUAT_CPP
#include "math/quat.h"

#include <cmath>
#include <new>

#include "as/register.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"

using math::Quat;
using math::Vec3;

// Natives of the script constructors and destructor (asCALL_CDECL_OBJLAST: the object comes last).
static void ConstructQuat(Quat* self) { new (self) Quat(); }
static void ConstructQuatFromArray(const f32& pv, Quat* self) { new (self) Quat(&pv); }
static void ConstructQuatFromXYZW(f32 x, f32 y, f32 z, f32 w, Quat* self) { new (self) Quat(x, y, z, w); }
static void DestructQuat(Quat* self) { self->~Quat(); }

namespace math {

// 0x71002e2c10
Quat Quat::FromRotationMatrix(const Mtx43& value) { return Quat(nn::util::neon::QuaternionFromMatrix(value._m)); }

// The rotation by an angle about an axis.
Quat Quat::FromAxisAngle(const Vec3& axis, f32 radian) {
    f32 lengthSquared;
    float32x4_t unitAxis = nn::util::neon::VectorNormalize(&lengthSquared, axis._v);
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, radian * 0.5f);
    return Quat(vsetq_lane_f32(c, vmulq_n_f32(unitAxis, s), 3));
}

// The rotation that turns one direction into another.
Quat Quat::MakeVectorRotation(const Vec3& from, const Vec3& to) {
    return Quat(nn::util::neon::QuaternionMakeVectorRotation(from._v, to._v));
}

const Quat& Quat::Zero() {
    static const Quat identity(nn::util::Quaternion::ConstantIdentity);
    return identity;
}

}  // namespace math

// Natives of the functions of namespace math::Quat that call the class's out-of-line members.
static Quat Slerp(const Quat& a, const Quat& b, f32 t) { return Quat::Slerp(a, b, t); }
// A smooth step between rotations, through four control rotations.
static Quat Squad(const Quat& a, const Quat& b, const Quat& c, const Quat& d, f32 t) {
    return Quat::Squad(a, b, c, d, t);
}
// The rotation made of the three angles yaw, pitch and roll.
static Quat FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll) { return Quat::FromYawPitchRoll(yaw, pitch, roll); }

// The script API of the value type math::Quat.
static as::RegisterObjectType s_TypeQuat("math", "Quat", sizeof(Quat), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_QuatConstruct("math", "Quat", asFUNCTION(ConstructQuat), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_QuatConstruct2("math", "Quat", asFUNCTION(ConstructQuatFromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_QuatConstruct3("math", "Quat", asFUNCTION(ConstructQuatFromXYZW), "void f(f32 x, f32 y, f32 z, f32 w)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_QuatDestruct("math", "Quat", asFUNCTION(DestructQuat), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Quat_get_x("math", "Quat", asMETHOD(Quat, get_x), "f32 get_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_get_y("math", "Quat", asMETHOD(Quat, get_y), "f32 get_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_get_z("math", "Quat", asMETHOD(Quat, get_z), "f32 get_z() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_get_w("math", "Quat", asMETHOD(Quat, get_w), "f32 get_w() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_set_x("math", "Quat", asMETHOD(Quat, set_x), "void set_x(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_set_y("math", "Quat", asMETHOD(Quat, set_y), "void set_y(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_set_z("math", "Quat", asMETHOD(Quat, set_z), "void set_z(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_set_w("math", "Quat", asMETHOD(Quat, set_w), "void set_w(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Set("math", "Quat", asMETHOD(Quat, Set), "void Set(as_f32 x, as_f32 y, as_f32 z, as_f32 w)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opAssign("math", "Quat", asMETHOD(Quat, operator=), "Quat &opAssign(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opEquals("math", "Quat", asMETHOD(Quat, operator==), "bool opEquals(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opNeg("math", "Quat", asMETHODPR(Quat, operator-, () const, Quat), "Quat opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opAdd("math", "Quat", asMETHOD(Quat, operator+), "Quat opAdd(const Quat &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opSub("math", "Quat", asMETHODPR(Quat, operator-, (const Quat&) const, Quat), "Quat opSub(const Quat &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opMul("math", "Quat", asMETHOD(Quat, operator*), "Quat opMul(const Quat &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opDiv("math", "Quat", asMETHOD(Quat, operator/), "Quat opDiv(const Quat &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opAddAssign("math", "Quat", asMETHOD(Quat, operator+=), "Quat &opAddAssign(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opSubAssign("math", "Quat", asMETHOD(Quat, operator-=), "Quat &opSubAssign(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opMulAssign("math", "Quat", asMETHOD(Quat, operator*=), "Quat &opMulAssign(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_opDivAssign("math", "Quat", asMETHOD(Quat, operator/=), "Quat &opDivAssign(const Quat &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Conjugate("math", "Quat", asMETHOD(Quat, Conjugate), "void Conjugate()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Inverse("math", "Quat", asMETHODPR(Quat, Inverse, (), void), "void Inverse()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Rotate("math", "Quat", asMETHOD(Quat, Rotate), "Vec3 Rotate(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Normalize("math", "Quat", asMETHODPR(Quat, Normalize, (), bool), "bool Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Dot("math", "Quat", asMETHODPR(Quat, Dot, (const Quat&) const, f32), "as_f32 Dot(const Quat& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_Length("math", "Quat", asMETHOD(Quat, Length), "as_f32 Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_LengthSquared("math", "Quat", asMETHOD(Quat, LengthSquared), "as_f32 LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_ToAxisAngle("math", "Quat", asMETHOD(Quat, ToAxisAngle), "Vec3 ToAxisAngle() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_ToEulerianAngle("math", "Quat", asMETHODPR(Quat, ToEulerianAngle, () const, Vec3), "Vec3 ToEulerianAngle() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Quat_ToEulerianAngle2("math", "Quat", asMETHODPR(Quat, ToEulerianAngle, (f32&, f32&, f32&) const, void), "void ToEulerianAngle(as_f32& yaw, as_f32& pitch, as_f32& roll) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Dot("math::Quat", asFUNCTIONPR(Quat::Dot, (const Quat&, const Quat&), f32), "f32 Dot(const Quat& a, const Quat& b)");
// Quat::Normalize(const Quat&) is emitted here from its inline definition in math/quat.h:
// 0x71002e2910 (Quat::Normalize(const Quat&))
static as::RegisterGlobalFunction s_Normalize("math::Quat", asFUNCTIONPR(Quat::Normalize, (const Quat&), Quat), "Quat Normalize(const Quat& value)");
static as::RegisterGlobalFunction s_Inverse("math::Quat", asFUNCTIONPR(Quat::Inverse, (const Quat&), Quat), "Quat Inverse(const Quat& value)");
static as::RegisterGlobalFunction s_Lerp("math::Quat", asFUNCTION(Quat::Lerp), "Quat Lerp(const Quat& a, const Quat& b, f32 t)");
static as::RegisterGlobalFunction s_Slerp("math::Quat", asFUNCTION(Slerp), "Quat Slerp(const Quat& a, const Quat& b, f32 t)");
static as::RegisterGlobalFunction s_Squad("math::Quat", asFUNCTION(Squad), "Quat Squad(const Quat& a, const Quat& b, const Quat& c, const Quat& d, f32 t)");
static as::RegisterGlobalFunction s_FromYawPitchRoll("math::Quat", asFUNCTION(FromYawPitchRoll), "Quat FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll)");
// Quat::FromEulerianAngle(f32, f32, f32) and Quat::FromEulerianAngle(const Vec3&) are emitted
// here from their inline definitions in math/quat.h:
// 0x71002e2a10 (Quat::FromEulerianAngle(f32, f32, f32))
// 0x71002e2b10 (Quat::FromEulerianAngle(const Vec3&))
static as::RegisterGlobalFunction s_FromEulerianAngle("math::Quat", asFUNCTIONPR(Quat::FromEulerianAngle, (f32, f32, f32), Quat), "Quat FromEulerianAngle(const f32 yaw, const f32 pitch, const f32 roll)");
static as::RegisterGlobalFunction s_FromEulerianAngle2("math::Quat", asFUNCTIONPR(Quat::FromEulerianAngle, (const Vec3&), Quat), "Quat FromEulerianAngle(const Vec3& rot)");
static as::RegisterGlobalFunction s_FromRotationMatrix("math::Quat", asFUNCTION(Quat::FromRotationMatrix), "Quat FromRotationMatrix(const Mtx43& value)");
static as::RegisterGlobalFunction s_FromAxisAngle("math::Quat", asFUNCTION(Quat::FromAxisAngle), "Quat FromAxisAngle(const Vec3& axis, f32 radian)");
static as::RegisterGlobalFunction s_MakeVectorRotation("math::Quat", asFUNCTION(Quat::MakeVectorRotation), "Quat MakeVectorRotation(const Vec3& from, const Vec3& to)");
static as::RegisterGlobalFunction s_Zero("math::Quat", asFUNCTION(Quat::Zero), "const Quat& Zero()");
