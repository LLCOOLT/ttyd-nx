// The script value types math::Mtx43 and math::Mtx44: their natives and registration.

#include "math/matrix.h"

#include <new>

#include "as/register.h"
#include "math/quat.h"

using math::Mtx43;
using math::Mtx44;
using math::Quat;
using math::Vec3;
using math::Vec4;

// Natives of the script constructors and destructors (asCALL_CDECL_OBJLAST: the object comes last).
static void ConstructMtx43(Mtx43* self) { new (self) Mtx43(); }
// 0x71002dfce0
static void ConstructMtx43FromArray(const f32& pv, Mtx43* self) { new (self) Mtx43(&pv); }

static void ConstructMtx43FromElements(f32 m00, f32 m01, f32 m02, f32 m10, f32 m11, f32 m12, f32 m20, f32 m21,
                                       f32 m22, f32 m30, f32 m31, f32 m32, Mtx43* self) {
    new (self) Mtx43(m00, m01, m02, m10, m11, m12, m20, m21, m22, m30, m31, m32);
}

static void ConstructMtx43FromAxes(const Vec3& axisX, const Vec3& axisY, const Vec3& axisZ, const Vec3& axisW,
                                   Mtx43* self) {
    new (self) Mtx43(axisX, axisY, axisZ, axisW);
}

static void DestructMtx43(Mtx43* self) { self->~Mtx43(); }

static void ConstructMtx44(Mtx44* self) { new (self) Mtx44(); }
static void ConstructMtx44FromArray(const f32& pv, Mtx44* self) { new (self) Mtx44(&pv); }

static void ConstructMtx44FromElements(f32 m00, f32 m01, f32 m02, f32 m03, f32 m10, f32 m11, f32 m12, f32 m13,
                                       f32 m20, f32 m21, f32 m22, f32 m23, f32 m30, f32 m31, f32 m32, f32 m33,
                                       Mtx44* self) {
    new (self) Mtx44(m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23, m30, m31, m32, m33);
}

static void ConstructMtx44FromAxes(const Vec4& axisX, const Vec4& axisY, const Vec4& axisZ, const Vec4& axisW,
                                   Mtx44* self) {
    new (self) Mtx44(axisX, axisY, axisZ, axisW);
}

static void DestructMtx44(Mtx44* self) { self->~Mtx44(); }

namespace math {

const Mtx43& Mtx43::Zero() {
    static const Mtx43 zero(nn::util::MatrixRowMajor4x3f::ConstantZero);
    return zero;
}

const Mtx43& Mtx43::Identity() {
    static const Mtx43 identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return identity;
}

const Mtx44& Mtx44::Zero() {
    static const Mtx44 zero(nn::util::MatrixRowMajor4x4f::ConstantZero);
    return zero;
}

const Mtx44& Mtx44::Identity() {
    static const Mtx44 identity(nn::util::MatrixRowMajor4x4f::ConstantIdentity);
    return identity;
}

}  // namespace math

namespace math {

void Mtx43::Transpose() { nn::util::neon::MatrixTranspose4x3(&_m, _m.val[0], _m.val[1], _m.val[2]); }

// 0x71002dfe34
bool Mtx43::Inverse() {
    f32 determinant;
    _m = nn::util::neon::MatrixInverse4x3(&determinant, _m);
    return determinant != 0.0f;
}

// 0x71002dff94
bool Mtx43::InverseTranspose() {
    f32 determinant;
    float32x4x4_t inverse = nn::util::neon::MatrixInverse4x3(&determinant, _m);
    nn::util::neon::MatrixTranspose4x3(&_m, inverse.val[0], inverse.val[1], inverse.val[2]);
    return determinant != 0.0f;
}

// 0x71002e03b0
Mtx43 Mtx43::MakeRotation(const Quat& value) { return Mtx43(nn::util::neon::MatrixFromQuaternion(value._v)); }

Mtx43 Mtx43::MakeTranspose(const Mtx43& value) {
    Mtx43 m;
    nn::util::neon::MatrixTranspose4x3(&m._m, value._m.val[0], value._m.val[1], value._m.val[2]);
    return m;
}

void Mtx44::Transpose() { _m = nn::util::neon::MatrixTranspose4x4(_m); }

// 0x71002e07a4
bool Mtx44::Inverse() {
    f32 determinant;
    _m = nn::util::neon::MatrixInverse4x4(&determinant, _m);
    return determinant != 0.0f;
}

// 0x71002e0970
bool Mtx44::InverseTranspose() {
    f32 determinant;
    _m = nn::util::neon::MatrixTranspose4x4(nn::util::neon::MatrixInverse4x4(&determinant, _m));
    return determinant != 0.0f;
}

Mtx44 Mtx44::MakeTranspose(const Mtx44& value) { return Mtx44(nn::util::neon::MatrixTranspose4x4(value._m)); }

// 0x71002e0dd0
Mtx44 Mtx44::PerspectiveRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip) {
    f32 depth = farClip - nearClip;
    return Mtx44((nearClip + nearClip) / width, 0.0f, 0.0f, 0.0f,  //
                 0.0f, (nearClip + nearClip) / height, 0.0f, 0.0f,  //
                 0.0f, 0.0f, -farClip / depth, -1.0f,  //
                 0.0f, 0.0f, (-nearClip * farClip) / depth, 0.0f);
}

// 0x71002e0e50
Mtx44 Mtx44::PerspectiveOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip, f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    return Mtx44(rcpWidth * (nearClip + nearClip), 0.0f, 0.0f, 0.0f,  //
                 0.0f, (nearClip + nearClip) * rcpHeight, 0.0f, 0.0f,  //
                 (left + right) * rcpWidth, (bottom + top) * rcpHeight, rcpDepth * farClip, -1.0f,  //
                 0.0f, 0.0f, nearClip * farClip * rcpDepth, 0.0f);
}

// 0x71002e0ed0
Mtx44 Mtx44::OrthographicRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip) {
    f32 depth = farClip - nearClip;
    return Mtx44(2.0f / width, 0.0f, 0.0f, 0.0f,  //
                 0.0f, 2.0f / height, 0.0f, 0.0f,  //
                 0.0f, 0.0f, -1.0f / depth, 0.0f,  //
                 0.0f, 0.0f, -nearClip / depth, 1.0f);
}

// 0x71002e0f40
Mtx44 Mtx44::OrthographicOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip,
                                               f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    return Mtx44(rcpWidth + rcpWidth, 0.0f, 0.0f, 0.0f,  //
                 0.0f, rcpHeight + rcpHeight, 0.0f, 0.0f,  //
                 0.0f, 0.0f, rcpDepth, 0.0f,  //
                 rcpWidth * -(left + right), rcpHeight * -(bottom + top), rcpDepth * nearClip, 1.0f);
}

}  // namespace math

// Natives of the functions of namespaces math::Mtx43 and math::Mtx44 whose bodies live with the
// classes.
static Mtx43 MakeRotation(const Vec3& radian) { return Mtx43::MakeRotation(radian); }
static Mtx43 LookAtRightHanded(const Vec3& position, const Vec3& target, const Vec3& upward) {
    return Mtx43::LookAtRightHanded(position, target, upward);
}
static Mtx43 LookToRightHanded(const Vec3& position, const Vec3& direction, const Vec3& upward) {
    return Mtx43::LookToRightHanded(position, direction, upward);
}
static Mtx44 PerspectiveFieldOfViewRightHanded(f32 fieldOfView, f32 aspectRatio, f32 nearClip, f32 farClip) {
    return Mtx44::PerspectiveFieldOfViewRightHanded(fieldOfView, aspectRatio, nearClip, farClip);
}

// The script API of the value types math::Mtx43 and math::Mtx44.
static as::RegisterObjectType s_TypeMtx43("math", "Mtx43", sizeof(Mtx43), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK | asOBJ_APP_CLASS_ALLFLOATS);
static as::RegisterObjectBehaviour s_Mtx43Construct("math", "Mtx43", asFUNCTION(ConstructMtx43), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx43Construct2("math", "Mtx43", asFUNCTION(ConstructMtx43FromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx43Construct3("math", "Mtx43", asFUNCTION(ConstructMtx43FromElements), "void f(f32 m00, f32 m01, f32 m02, f32 m10, f32 m11, f32 m12, f32 m20, f32 m21, f32 m22, f32 m30, f32 m31, f32 m32)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx43Construct4("math", "Mtx43", asFUNCTION(ConstructMtx43FromAxes), "void f(const Vec3& axisX, const Vec3& axisY, const Vec3& axisZ, const Vec3& axisW)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx43Destruct("math", "Mtx43", asFUNCTION(DestructMtx43), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Mtx43_get_axis_x("math", "Mtx43", asMETHODPR(Mtx43, get_axis_x, () const, Vec3), "Vec3 get_axis_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_get_axis_y("math", "Mtx43", asMETHODPR(Mtx43, get_axis_y, () const, Vec3), "Vec3 get_axis_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_get_axis_z("math", "Mtx43", asMETHODPR(Mtx43, get_axis_z, () const, Vec3), "Vec3 get_axis_z() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_get_axis_w("math", "Mtx43", asMETHODPR(Mtx43, get_axis_w, () const, Vec3), "Vec3 get_axis_w() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_set_axis_x("math", "Mtx43", asMETHODPR(Mtx43, set_axis_x, (const Vec3&), void), "void set_axis_x(const Vec3& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_set_axis_y("math", "Mtx43", asMETHODPR(Mtx43, set_axis_y, (const Vec3&), void), "void set_axis_y(const Vec3& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_set_axis_z("math", "Mtx43", asMETHODPR(Mtx43, set_axis_z, (const Vec3&), void), "void set_axis_z(const Vec3& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_set_axis_w("math", "Mtx43", asMETHODPR(Mtx43, set_axis_w, (const Vec3&), void), "void set_axis_w(const Vec3& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_Set("math", "Mtx43", asMETHODPR(Mtx43, Set, (const Vec3&, const Vec3&, const Vec3&, const Vec3&), void), "void Set(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& w)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_SetScale("math", "Mtx43", asMETHODPR(Mtx43, SetScale, (const Vec3&), void), "void SetScale(const Vec3& v)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_SetTranslate("math", "Mtx43", asMETHODPR(Mtx43, SetTranslate, (const Vec3&), void), "void SetTranslate(const Vec3& v)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_SetRotate("math", "Mtx43", asMETHODPR(Mtx43, SetRotate, (const Quat&), void), "void SetRotate(const Quat& v)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_SetRotate2("math", "Mtx43", asMETHODPR(Mtx43, SetRotate, (const Vec3&), void), "void SetRotate(const Vec3& v)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_Transpose("math", "Mtx43", asMETHODPR(Mtx43, Transpose, (), void), "void Transpose()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_Inverse("math", "Mtx43", asMETHODPR(Mtx43, Inverse, (), bool), "bool Inverse()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_InverseTranspose("math", "Mtx43", asMETHODPR(Mtx43, InverseTranspose, (), bool), "bool InverseTranspose()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_Transform("math", "Mtx43", asMETHODPR(Mtx43, Transform, (const Vec3&) const, Vec3), "Vec3 Transform(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_TransformNormal("math", "Mtx43", asMETHODPR(Mtx43, TransformNormal, (const Vec3&) const, Vec3), "Vec3 TransformNormal(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opAssign("math", "Mtx43", asMETHODPR(Mtx43, operator=, (const Mtx43&), Mtx43&), "Mtx43 &opAssign(const Mtx43 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opEquals("math", "Mtx43", asMETHODPR(Mtx43, operator==, (const Mtx43&) const, bool), "bool opEquals(const Mtx43 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opNeg("math", "Mtx43", asMETHODPR(Mtx43, operator-, () const, Mtx43), "Mtx43 opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opAdd("math", "Mtx43", asMETHODPR(Mtx43, operator+, (const Mtx43&) const, Mtx43), "Mtx43 opAdd(const Mtx43 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opSub("math", "Mtx43", asMETHODPR(Mtx43, operator-, (const Mtx43&) const, Mtx43), "Mtx43 opSub(const Mtx43 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opMul("math", "Mtx43", asMETHODPR(Mtx43, operator*, (const Mtx43&) const, Mtx43), "Mtx43 opMul(const Mtx43 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opMul2("math", "Mtx43", asMETHODPR(Mtx43, operator*, (const Mtx44&) const, Mtx44), "Mtx44 opMul(const Mtx44 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opMul3("math", "Mtx43", asMETHODPR(Mtx43, operator*, (f32) const, Mtx43), "Mtx43 opMul(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opDiv("math", "Mtx43", asMETHODPR(Mtx43, operator/, (f32) const, Mtx43), "Mtx43 opDiv(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opAddAssign("math", "Mtx43", asMETHODPR(Mtx43, operator+=, (const Mtx43&), Mtx43&), "Mtx43 &opAddAssign(const Mtx43 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opSubAssign("math", "Mtx43", asMETHODPR(Mtx43, operator-=, (const Mtx43&), Mtx43&), "Mtx43 &opSubAssign(const Mtx43 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opMulAssign("math", "Mtx43", asMETHODPR(Mtx43, operator*=, (const Mtx43&), Mtx43&), "Mtx43 &opMulAssign(const Mtx43 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opMulAssign2("math", "Mtx43", asMETHODPR(Mtx43, operator*=, (f32), Mtx43&), "Mtx43 &opMulAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx43_opDivAssign("math", "Mtx43", asMETHODPR(Mtx43, operator/=, (f32), Mtx43&), "Mtx43 &opDivAssign(f32)", asCALL_THISCALL);
static as::RegisterGlobalFunction s_MakeTranslation("math::Mtx43", asFUNCTION(Mtx43::MakeTranslation), "Mtx43 MakeTranslation(const Vec3& value)");
static as::RegisterGlobalFunction s_MakeScale("math::Mtx43", asFUNCTION(Mtx43::MakeScale), "Mtx43 MakeScale(const Vec3& value)");
static as::RegisterGlobalFunction s_MakeRotation("math::Mtx43", asFUNCTIONPR(MakeRotation, (const Vec3&), Mtx43), "Mtx43 MakeRotation(const Vec3& radian)");
static as::RegisterGlobalFunction s_MakeRotation2("math::Mtx43", asFUNCTIONPR(Mtx43::MakeRotation, (const Quat&), Mtx43), "Mtx43 MakeRotation(const Quat& value)");
static as::RegisterGlobalFunction s_MakeTranspose("math::Mtx43", asFUNCTIONPR(Mtx43::MakeTranspose, (const Mtx43&), Mtx43), "Mtx43 MakeTranspose(const Mtx43& value)");
static as::RegisterGlobalFunction s_LookAtRightHanded("math::Mtx43", asFUNCTION(LookAtRightHanded), "Mtx43 LookAtRightHanded(const Vec3& position, const Vec3& target, const Vec3& upward)");
static as::RegisterGlobalFunction s_LookToRightHanded("math::Mtx43", asFUNCTION(LookToRightHanded), "Mtx43 LookToRightHanded(const Vec3& position, const Vec3& direction, const Vec3& upward)");
static as::RegisterGlobalFunction s_ToMatrix4x4f("math::Mtx43", asFUNCTION(Mtx43::ToMatrix4x4f), "Mtx44 ToMatrix4x4f(const Mtx43& value)");
static as::RegisterGlobalFunction s_Zero("math::Mtx43", asFUNCTIONPR(Mtx43::Zero, (), const Mtx43&), "const Mtx43& Zero()");
static as::RegisterGlobalFunction s_Identity("math::Mtx43", asFUNCTIONPR(Mtx43::Identity, (), const Mtx43&), "const Mtx43& Identity()");
static as::RegisterObjectType s_TypeMtx44("math", "Mtx44", sizeof(Mtx44), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK | asOBJ_APP_CLASS_ALLFLOATS);
static as::RegisterObjectBehaviour s_Mtx44Construct("math", "Mtx44", asFUNCTION(ConstructMtx44), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx44Construct2("math", "Mtx44", asFUNCTION(ConstructMtx44FromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx44Construct3("math", "Mtx44", asFUNCTION(ConstructMtx44FromElements), "void f(f32 m00, f32 m01, f32 m02, f32 m03, f32 m10, f32 m11, f32 m12, f32 m13, f32 m20, f32 m21, f32 m22, f32 m23, f32 m30, f32 m31, f32 m32, f32 m33)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx44Construct4("math", "Mtx44", asFUNCTION(ConstructMtx44FromAxes), "void f(const Vec4& axisX, const Vec4& axisY, const Vec4& axisZ, const Vec4& axisW)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Mtx44Destruct("math", "Mtx44", asFUNCTION(DestructMtx44), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Mtx44_get_axis_x("math", "Mtx44", asMETHODPR(Mtx44, get_axis_x, () const, Vec4), "Vec4 get_axis_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_get_axis_y("math", "Mtx44", asMETHODPR(Mtx44, get_axis_y, () const, Vec4), "Vec4 get_axis_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_get_axis_z("math", "Mtx44", asMETHODPR(Mtx44, get_axis_z, () const, Vec4), "Vec4 get_axis_z() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_get_axis_w("math", "Mtx44", asMETHODPR(Mtx44, get_axis_w, () const, Vec4), "Vec4 get_axis_w() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_set_axis_x("math", "Mtx44", asMETHODPR(Mtx44, set_axis_x, (const Vec4&), void), "void set_axis_x(const Vec4& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_set_axis_y("math", "Mtx44", asMETHODPR(Mtx44, set_axis_y, (const Vec4&), void), "void set_axis_y(const Vec4& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_set_axis_z("math", "Mtx44", asMETHODPR(Mtx44, set_axis_z, (const Vec4&), void), "void set_axis_z(const Vec4& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_set_axis_w("math", "Mtx44", asMETHODPR(Mtx44, set_axis_w, (const Vec4&), void), "void set_axis_w(const Vec4& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_Set("math", "Mtx44", asMETHODPR(Mtx44, Set, (const Vec4&, const Vec4&, const Vec4&, const Vec4&), void), "void Set(const Vec4& x, const Vec4& y, const Vec4& z, const Vec4& w)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_Transpose("math", "Mtx44", asMETHODPR(Mtx44, Transpose, (), void), "void Transpose()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_Inverse("math", "Mtx44", asMETHODPR(Mtx44, Inverse, (), bool), "bool Inverse()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_InverseTranspose("math", "Mtx44", asMETHODPR(Mtx44, InverseTranspose, (), bool), "bool InverseTranspose()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_Transform("math", "Mtx44", asMETHODPR(Mtx44, Transform, (const Vec4&) const, Vec4), "Vec4 Transform(const Vec4& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_TransformCoord("math", "Mtx44", asMETHODPR(Mtx44, TransformCoord, (const Vec3&) const, Vec3), "Vec3 TransformCoord(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opAssign("math", "Mtx44", asMETHODPR(Mtx44, operator=, (const Mtx44&), Mtx44&), "Mtx44 &opAssign(const Mtx44 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opEquals("math", "Mtx44", asMETHODPR(Mtx44, operator==, (const Mtx44&) const, bool), "bool opEquals(const Mtx44 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opNeg("math", "Mtx44", asMETHODPR(Mtx44, operator-, () const, Mtx44), "Mtx44 opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opAdd("math", "Mtx44", asMETHODPR(Mtx44, operator+, (const Mtx44&) const, Mtx44), "Mtx44 opAdd(const Mtx44 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opSub("math", "Mtx44", asMETHODPR(Mtx44, operator-, (const Mtx44&) const, Mtx44), "Mtx44 opSub(const Mtx44 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opMul("math", "Mtx44", asMETHODPR(Mtx44, operator*, (const Mtx44&) const, Mtx44), "Mtx44 opMul(const Mtx44 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opMul2("math", "Mtx44", asMETHODPR(Mtx44, operator*, (const Mtx43&) const, Mtx44), "Mtx44 opMul(const Mtx43 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opMul3("math", "Mtx44", asMETHODPR(Mtx44, operator*, (f32) const, Mtx44), "Mtx44 opMul(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opDiv("math", "Mtx44", asMETHODPR(Mtx44, operator/, (f32) const, Mtx44), "Mtx44 opDiv(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opAddAssign("math", "Mtx44", asMETHODPR(Mtx44, operator+=, (const Mtx44&), Mtx44&), "Mtx44 &opAddAssign(const Mtx44 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opSubAssign("math", "Mtx44", asMETHODPR(Mtx44, operator-=, (const Mtx44&), Mtx44&), "Mtx44 &opSubAssign(const Mtx44 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opMulAssign("math", "Mtx44", asMETHODPR(Mtx44, operator*=, (const Mtx44&), Mtx44&), "Mtx44 &opMulAssign(const Mtx44 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opMulAssign2("math", "Mtx44", asMETHODPR(Mtx44, operator*=, (f32), Mtx44&), "Mtx44 &opMulAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Mtx44_opDivAssign("math", "Mtx44", asMETHODPR(Mtx44, operator/=, (f32), Mtx44&), "Mtx44 &opDivAssign(f32)", asCALL_THISCALL);
static as::RegisterGlobalFunction s_MakeTranspose2("math::Mtx44", asFUNCTIONPR(Mtx44::MakeTranspose, (const Mtx44&), Mtx44), "Mtx44 MakeTranspose(const Mtx44& value)");
static as::RegisterGlobalFunction s_PerspectiveRightHanded("math::Mtx44", asFUNCTION(Mtx44::PerspectiveRightHanded), "Mtx44 PerspectiveRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip)");
static as::RegisterGlobalFunction s_PerspectiveFieldOfViewRightHanded("math::Mtx44", asFUNCTION(PerspectiveFieldOfViewRightHanded), "Mtx44 PerspectiveFieldOfViewRightHanded(f32 fieldOfView, f32 aspectRatio, f32 nearClip, f32 farClip)");
static as::RegisterGlobalFunction s_PerspectiveOffCenterRightHanded("math::Mtx44", asFUNCTION(Mtx44::PerspectiveOffCenterRightHanded), "Mtx44 PerspectiveOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip, f32 farClip)");
static as::RegisterGlobalFunction s_OrthographicRightHanded("math::Mtx44", asFUNCTION(Mtx44::OrthographicRightHanded), "Mtx44 OrthographicRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip)");
static as::RegisterGlobalFunction s_OrthographicOffCenterRightHanded("math::Mtx44", asFUNCTION(Mtx44::OrthographicOffCenterRightHanded), "Mtx44 OrthographicOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip, f32 farClip)");
static as::RegisterGlobalFunction s_ToMatrix4x3f("math::Mtx44", asFUNCTION(Mtx44::ToMatrix4x3f), "Mtx43 ToMatrix4x3f(const Mtx44& value)");
static as::RegisterGlobalFunction s_Zero2("math::Mtx44", asFUNCTIONPR(Mtx44::Zero, (), const Mtx44&), "const Mtx44& Zero()");
static as::RegisterGlobalFunction s_Identity2("math::Mtx44", asFUNCTIONPR(Mtx44::Identity, (), const Mtx44&), "const Mtx44& Identity()");
