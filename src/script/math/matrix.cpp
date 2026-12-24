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

/** Natives of the script constructors and destructors (asCALL_CDECL_OBJLAST: the object comes last). */
static void ConstructMtx43(Mtx43* self) {
    new (self) Mtx43();
}
/** A matrix from twelve floats, row by row. */
static void ConstructMtx43FromArray(const f32& pv, Mtx43* self) {
    const f32* p = &pv;
    float32x2_t xy0 = {p[0], p[1]};
    float32x2_t z0 = {p[2], 0.0f};
    float32x4_t row0 = vcombine_f32(xy0, z0);
    float32x2_t xy1 = {p[3], p[4]};
    float32x2_t z1 = {p[5], 0.0f};
    float32x2_t xy2 = {p[6], p[7]};
    float32x2_t z2 = {p[8], 0.0f};
    float32x4_t row1 = vcombine_f32(xy1, z1);
    float32x4_t row2 = vcombine_f32(xy2, z2);
    float32x4x4_t m = {{row0, row1, row2, nn::util::neon::VectorSet(p[9], p[10], p[11])}};
    new (self) Mtx43(m);
}

static void ConstructMtx43FromElements(f32 m00, f32 m01, f32 m02, f32 m10, f32 m11, f32 m12, f32 m20, f32 m21,
                                       f32 m22, f32 m30, f32 m31, f32 m32, Mtx43* self) {
    new (self) Mtx43(m00, m01, m02, m10, m11, m12, m20, m21, m22, m30, m31, m32);
}

static void ConstructMtx43FromAxes(const Vec3& axisX, const Vec3& axisY, const Vec3& axisZ, const Vec3& axisW,
                                   Mtx43* self) {
    new (self) Mtx43(axisX, axisY, axisZ, axisW);
}

static void DestructMtx43(Mtx43* self) {
    self->~Mtx43();
}

static void ConstructMtx44(Mtx44* self) {
    new (self) Mtx44();
}
static void ConstructMtx44FromArray(const f32& pv, Mtx44* self) {
    new (self) Mtx44(&pv);
}

static void ConstructMtx44FromElements(f32 m00, f32 m01, f32 m02, f32 m03, f32 m10, f32 m11, f32 m12, f32 m13,
                                       f32 m20, f32 m21, f32 m22, f32 m23, f32 m30, f32 m31, f32 m32, f32 m33,
                                       Mtx44* self) {
    new (self) Mtx44(m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23, m30, m31, m32, m33);
}

static void ConstructMtx44FromAxes(const Vec4& axisX, const Vec4& axisY, const Vec4& axisZ, const Vec4& axisW,
                                   Mtx44* self) {
    new (self) Mtx44(axisX, axisY, axisZ, axisW);
}

static void DestructMtx44(Mtx44* self) {
    self->~Mtx44();
}

namespace math {

/** The matrix with all values 0. */
const Mtx43& Mtx43::Zero() {
    static const Mtx43 zero(nn::util::MatrixRowMajor4x3f::ConstantZero);
    return zero;
}

/** The identity matrix. */
const Mtx43& Mtx43::Identity() {
    static const Mtx43 identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return identity;
}

/** The matrix with all values 0. */
const Mtx44& Mtx44::Zero() {
    static const Mtx44 zero(nn::util::MatrixRowMajor4x4f::ConstantZero);
    return zero;
}

/** The matrix that changes nothing. */
const Mtx44& Mtx44::Identity() {
    static const Mtx44 identity(nn::util::MatrixRowMajor4x4f::ConstantIdentity);
    return identity;
}

}  // namespace math

namespace math {

/** Exchanges the rows and columns of the rotation part; the translation becomes 0. */
void Mtx43::Transpose() {
    nn::util::neon::MatrixTranspose4x3(&_m, _m.val[0], _m.val[1], _m.val[2]);
}

/** The matrix that rotates by a quaternion. */
Mtx43 Mtx43::MakeRotation(const Quat& value) {
    using namespace nn::util::neon;
    const uint8x8_t SwizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const uint8x8_t PermuteAXBZ = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t PermuteBXAY = {16, 17, 18, 19, 4, 5, 6, 7};
    const uint8x8_t PermuteBWBW = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t PermuteAXBX = {0, 1, 2, 3, 16, 17, 18, 19};
    const uint8x8_t PermuteBYAW = {20, 21, 22, 23, 12, 13, 14, 15};
    const uint8x8_t PermuteBZAY = {24, 25, 26, 27, 4, 5, 6, 7};
    const uint8x8_t PermuteBWAW = {28, 29, 30, 31, 12, 13, 14, 15};
    const uint8x8_t PermuteBXBY = {16, 17, 18, 19, 20, 21, 22, 23};
    const uint8x8_t PermuteAZAW = {8, 9, 10, 11, 12, 13, 14, 15};

    float32x4_t q = value._v;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));

    float32x2_t yxx0_hi = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x2_t yxx0_lo = VectorSwizzle2(xyz, SwizzleYX);
    float32x4_t yxx0 = vcombine_f32(yxx0_lo, yxx0_hi);
    float32x4_t zzy0 = VectorSwizzle(xyz, SwizzleZZ, detail::SwizzleYW);
    float32x4_t sq1 = vmulq_f32(yxx0, yxx0);
    float32x4_t sq2 = vmulq_f32(zzy0, zzy0);
    sq1 = vaddq_f32(sq1, sq1);
    sq2 = vaddq_f32(sq2, sq2);
    const float32x4_t one = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diag = vsubq_f32(one, vaddq_f32(sq2, sq1));

    float32x4_t yzx0 = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t cross = vmulq_f32(yzx0, xyz);
    cross = vaddq_f32(cross, cross);
    float32x4_t zxy0 = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t wcross = vmulq_laneq_f32(zxy0, q, 3);
    wcross = vaddq_f32(wcross, wcross);

    float32x4_t add = vaddq_f32(cross, wcross);
    float32x4_t sub = vsubq_f32(cross, wcross);

    float32x4_t p2 = VectorPermute(add, sub, detail::PermuteAZBY, PermuteBWBW);
    float32x4_t p01 = VectorPermute(add, sub, PermuteAXBZ, PermuteBXAY);

    float32x4x4_t m;
    m.val[0] = VectorPermute(diag, p01, PermuteAXBX, PermuteBYAW);
    m.val[1] = VectorPermute(diag, p01, PermuteBZAY, PermuteBWAW);
    m.val[2] = VectorPermute(diag, p2, PermuteBXBY, PermuteAZAW);
    m.val[3] = VectorZero();
    return Mtx43(m);
}

/** A matrix with the rows and columns of `value` exchanged. */
Mtx43 Mtx43::MakeTranspose(const Mtx43& value) {
    Mtx43 m;
    nn::util::neon::MatrixTranspose4x3(&m._m, value._m.val[0], value._m.val[1], value._m.val[2]);
    return m;
}

/** Exchanges the rows and columns of the matrix. */
void Mtx44::Transpose() {
    _m = nn::util::neon::MatrixTranspose4x4(_m);
}

/** Inverts the matrix and exchanges its rows and columns. Returns false when it cannot be inverted. */
bool Mtx44::InverseTranspose() {
    f32 determinant;
    _m = InverseNeon(&determinant, _m);
    if (determinant != 0.0f) {
        nn::util::neon::MatrixTranspose4x4(&_m, _m);
    }
    return determinant != 0.0f;
}

/** A matrix with the rows and columns of `value` exchanged. */
Mtx44 Mtx44::MakeTranspose(const Mtx44& value) {
    return Mtx44(nn::util::neon::MatrixTranspose4x4(value._m));
}

/** The matrix for a view in perspective, with the size of the picture at the near end. */
Mtx44 Mtx44::PerspectiveRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip) {
    f32 depth = farClip - nearClip;
    f32 twoNear = nearClip + nearClip;
    f32 e00 = twoNear / width;
    f32 e11 = twoNear / height;
    f32 e22 = -farClip / depth;
    f32 e32 = (-nearClip * farClip) / depth;
    return Mtx44(Vec4(e00, 0.0f, 0.0f, 0.0f),
                 Vec4(0.0f, e11, 0.0f, 0.0f),
                 Vec4(0.0f, 0.0f, e22, -1.0f),
                 Vec4(0.0f, 0.0f, e32, 0.0f));
}

/** The matrix for a view in perspective whose middle may lie to one side. */
Mtx44 Mtx44::PerspectiveOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip, f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    f32 twoNear = nearClip + nearClip;
    float32x4x4_t m = {{{rcpWidth * twoNear, 0.0f, 0.0f, 0.0f},
                        {0.0f, twoNear * rcpHeight, 0.0f, 0.0f},
                        {(left + right) * rcpWidth, (bottom + top) * rcpHeight, rcpDepth * farClip, -1.0f},
                        {0.0f, 0.0f, nearClip * farClip * rcpDepth, 0.0f}}};
    return Mtx44(m);
}

/** The matrix for a view without perspective. */
Mtx44 Mtx44::OrthographicRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip) {
    f32 depth = farClip - nearClip;
    f32 e00 = 2.0f / width;
    f32 e11 = 2.0f / height;
    f32 e22 = -1.0f / depth;
    f32 e32 = -nearClip / depth;
    return Mtx44(Vec4(e00, 0.0f, 0.0f, 0.0f),
                 Vec4(0.0f, e11, 0.0f, 0.0f),
                 Vec4(0.0f, 0.0f, e22, 0.0f),
                 Vec4(0.0f, 0.0f, e32, 1.0f));
}

/** The matrix for a view without perspective whose middle may lie to one side. */
Mtx44 Mtx44::OrthographicOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip,
                                              f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    float32x4x4_t m = {{{rcpWidth + rcpWidth, 0.0f, 0.0f, 0.0f},
                        {0.0f, rcpHeight + rcpHeight, 0.0f, 0.0f},
                        {0.0f, 0.0f, rcpDepth, 0.0f},
                        {rcpWidth * -(left + right), rcpHeight * -(bottom + top), rcpDepth * nearClip, 1.0f}}};
    return Mtx44(m);
}

}  // namespace math

/** Natives of the functions of namespaces math::Mtx43 and math::Mtx44 whose bodies live with the classes. */
static Mtx43 MakeRotation(const Vec3& radian) {
    return Mtx43::MakeRotation(radian);
}
/** The matrix of a camera at `position` that looks at `target`. */
static Mtx43 LookAtRightHanded(const Vec3& position, const Vec3& target, const Vec3& upward) {
    return Mtx43::LookAtRightHanded(position, target, upward);
}

/** The matrix of a camera at `position` that looks in a direction. */
static Mtx43 LookToRightHanded(const Vec3& position, const Vec3& direction, const Vec3& upward) {
    return Mtx43::LookToRightHanded(position, direction, upward);
}

/** The matrix for a view in perspective, with the angle of the view and the shape of the picture. */
static Mtx44 PerspectiveFieldOfViewRightHanded(f32 fieldOfView, f32 aspectRatio, f32 nearClip, f32 farClip) {
    return Mtx44::PerspectiveFieldOfViewRightHanded(fieldOfView, aspectRatio, nearClip, farClip);
}

/** The script API of the value types math::Mtx43 and math::Mtx44. */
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
