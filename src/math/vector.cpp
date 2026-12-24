#include "math/vector.h"

#include <cmath>
#include <new>

#include "as/register.h"
#include "math/matrix.h"
#include "math/quat.h"

/** Natives of the script constructors and destructors (asCALL_CDECL_OBJLAST: the object comes last). */
static void ConstructVec2(math::Vec2* self) {
    new (self) math::Vec2();
}
/** The script constructor from numbers in a row, the first of them `pv`. */
static void ConstructVec2FromArray(const f32& pv, math::Vec2* self) {
    new (self) math::Vec2(&pv);
}
/** The script constructor from the components. */
static void ConstructVec2FromXY(f32 x, f32 y, math::Vec2* self) {
    new (self) math::Vec2(x, y);
}
/** The script constructor from a Vec3, without its z. */
static void ConstructVec2FromVec3(const math::Vec3& v, math::Vec2* self) {
    new (self) math::Vec2(v);
}
/** The script destructor. */
static void DestructVec2(math::Vec2* self) {
    self->~Vec2();
}

/** The script constructor without arguments. */
static void ConstructVec3(math::Vec3* self) {
    new (self) math::Vec3();
}
/** The script constructor from numbers in a row, the first of them `pv`. */
static void ConstructVec3FromArray(const f32& pv, math::Vec3* self) {
    new (self) math::Vec3(&pv);
}
/** The script constructor from the components. */
static void ConstructVec3FromXYZ(f32 x, f32 y, f32 z, math::Vec3* self) {
    new (self) math::Vec3(x, y, z);
}
/** The script constructor from a Vec2; z is 0. */
static void ConstructVec3FromVec2(const math::Vec2& v, math::Vec3* self) {
    new (self) math::Vec3(v);
}
/** The script destructor. */
static void DestructVec3(math::Vec3* self) {
    self->~Vec3();
}

/** The script constructor without arguments. */
static void ConstructVec4(math::Vec4* self) {
    new (self) math::Vec4();
}
/** The script constructor from numbers in a row, the first of them `pv`. */
static void ConstructVec4FromArray(const f32& pv, math::Vec4* self) {
    new (self) math::Vec4(&pv);
}
/** The script constructor from the components. */
static void ConstructVec4FromXYZW(f32 x, f32 y, f32 z, f32 w, math::Vec4* self) {
    new (self) math::Vec4(x, y, z, w);
}
/** The script destructor. */
static void DestructVec4(math::Vec4* self) {
    self->~Vec4();
}

namespace math {

/** The dot product of two vectors. */
f32 Vec2Static::Dot(const Vec2& a, const Vec2& b) {
    return a.Dot(b);
}
/** The cross product of two vectors. */
f32 Vec2Static::Cross(const Vec2& a, const Vec2& b) {
    return a.Cross(b);
}
/** The distance between two points. */
f32 Vec2Static::Distance(const Vec2& a, const Vec2& b) {
    return (b - a).Length();
}
/** The square of the distance between two points. */
f32 Vec2Static::DistanceSquared(const Vec2& a, const Vec2& b) {
    return (b - a).LengthSquared();
}

/** `value` made one unit long. */
Vec2 Vec2Static::Normalize(const Vec2& value) {
    if (value.x == 0.0f && value.y == 0.0f) {
        return Vec2(value.x, value.y);
    }
    return value / value.Length();
}

/** The larger x and the larger y of two vectors. */
Vec2 Vec2Static::Maximize(const Vec2& a, const Vec2& b) {
    return Vec2(a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y);
}

/** The smaller x and the smaller y of two vectors. */
Vec2 Vec2Static::Minimize(const Vec2& a, const Vec2& b) {
    return Vec2(a.x > b.x ? b.x : a.x, a.y > b.y ? b.y : a.y);
}

/** The vector `t` of the way from `a` to `b`. */
Vec2 Vec2Static::Lerp(const Vec2& a, const Vec2& b, f32 t) {
    return a + (b - a) * t;
}

/** `value` turned by `rotation` radians. */
Vec2 Vec2Static::Rotate(const Vec2& value, f32 rotation) {
    f32 sin = std::sin(rotation);
    f32 cos = std::cos(rotation);
    return Vec2(cos * value.x - sin * value.y, sin * value.x + cos * value.y);
}

/** The angle between two vectors in radians. */
f32 Vec2Static::Angle(const Vec2& a, const Vec2& b) {
    return a.Angle(b);
}

/** The zero vector. */
const Vec2& Vec2Static::Zero() {
    static const Vec2 zero(0.0f, 0.0f);
    return zero;
}

/** The vector with 1 in every component. */
const Vec2& Vec2Static::One() {
    static const Vec2 one(1.0f, 1.0f);
    return one;
}

/** The unit vector along x. */
const Vec2& Vec2Static::UnitX() {
    static const Vec2 unitX(1.0f, 0.0f);
    return unitX;
}

/** The unit vector along y. */
const Vec2& Vec2Static::UnitY() {
    static const Vec2 unitY(0.0f, 1.0f);
    return unitY;
}

namespace {

/** The 3D distance functions answer 0 rather than NaN. */
inline f32 NotNan(f32 value) {
    return std::isnan(value) ? 0.0f : value;
}

}  // namespace

/** The dot product of two vectors. */
f32 Vec3Static::Dot(const Vec3& a, const Vec3& b) {
    return a.Dot(b);
}
/** The distance between two points (also declared in snd/fnd/math.h with Angle and AddPolar). */
f32 Vec3Static::Distance(const Vec3& a, const Vec3& b) {
    return NotNan((a - b).Length());
}
/** The square of the distance between two points. */
f32 Vec3Static::DistanceSquared(const Vec3& a, const Vec3& b) {
    return NotNan((a - b).LengthSquared());
}

/** `value` made one unit long. */
Vec3 Vec3Static::Normalize(const Vec3& value) {
    f32 lengthSquared;
    return Vec3(nn::util::neon::VectorNormalize(&lengthSquared, value._v));
}

/** The cross product of two vectors. */
Vec3 Vec3Static::Cross(const Vec3& a, const Vec3& b) {
    return a.Cross(b);
}
/** The larger of the two vectors in each component. */
Vec3 Vec3Static::Maximize(const Vec3& a, const Vec3& b) {
    return Vec3(vmaxq_f32(a._v, b._v));
}
/** The smaller of the two vectors in each component. */
Vec3 Vec3Static::Minimize(const Vec3& a, const Vec3& b) {
    return Vec3(vminq_f32(a._v, b._v));
}
/** The vector `t` of the way from `a` to `b`. */
Vec3 Vec3Static::Lerp(const Vec3& a, const Vec3& b, f32 t) {
    return Vec3(nn::util::neon::VectorLerp(a._v, b._v, t));
}
/** The point `value` moved by `transform`. */
Vec3 Vec3Static::Transform(const Vec3& value, const Mtx43& transform) {
    return transform.Transform(value);
}
/** The direction `value` turned by `transform`. */
Vec3 Vec3Static::TransformNormal(const Vec3& value, const Mtx43& transform) {
    return transform.TransformNormal(value);
}
/** The point `value` moved by `transform` and divided by w. */
Vec3 Vec3Static::TransformCoord(const Vec3& value, const Mtx44& transform) {
    return transform.TransformCoord(value);
}
/** `value` turned by the quaternion `rotation`. */
Vec3 Vec3Static::Rotate(const Vec3& value, const Quat& rotation) {
    return Vec3(nn::util::neon::VectorRotate(value._v, rotation._v));
}

/** `value` turned by the angles of `rotation` about x, y and z, in radians. */
Vec3 Vec3Static::Rotate(const Vec3& value, const Vec3& rotation) {
    f32 yaw = rotation.get_z(), pitch = rotation.get_y(), roll = rotation.get_x();
    f64 cosYaw = std::cos(yaw * 0.5);
    f64 sinYaw = std::sin(yaw * 0.5);
    f64 cosRoll = std::cos(roll * 0.5);
    f64 sinRoll = std::sin(roll * 0.5);
    f64 cosPitch = std::cos(pitch * 0.5);
    f64 sinPitch = std::sin(pitch * 0.5);
    float32x4_t v;
    f64 cYcR = cosYaw * cosRoll;
    f32 fw = static_cast<f32>(cYcR * cosPitch + sinYaw * sinRoll * sinPitch);
    f64 cYsR = cosYaw * sinRoll;
    f64 sYcR = sinYaw * cosRoll;
    f32 fy = static_cast<f32>(cYcR * sinPitch + sinYaw * sinRoll * cosPitch);
    f32 fx = static_cast<f32>(cYsR * cosPitch - sYcR * sinPitch);
    v = vsetq_lane_f32(fx, v, 0);
    v = vsetq_lane_f32(fy, v, 1);
    v = vsetq_lane_f32(fw, v, 3);
    f32 fz = static_cast<f32>(sYcR * cosPitch - cYsR * sinPitch);
    v = vsetq_lane_f32(fz, v, 2);
    return Vec3(nn::util::neon::VectorRotate(value._v, v));
}

/** The angle between two vectors in radians. */
f32 Vec3Static::Angle(const Vec3& a, const Vec3& b) {
    return a.Angle(b);
}

/** The vector with x and z; the other component is 0. */
Vec3 Vec3Static::XZ(f32 x, f32 z) {
    return Vec3(x, 0.0f, z);
}
/** The dot product of two vectors with y left out. */
f32 Vec3Static::XZ_Dot(const Vec3& a, const Vec3& b) {
    return Dot(a.XZ(), b.XZ());
}
/** The distance between two points with y left out. */
f32 Vec3Static::XZ_Distance(const Vec3& a, const Vec3& b) {
    return Distance(a.XZ(), b.XZ());
}
/** The square of the distance between two points with y left out. */
f32 Vec3Static::XZ_DistanceSquared(const Vec3& a, const Vec3& b) {
    return DistanceSquared(a.XZ(), b.XZ());
}
/** `value` made one unit long with y left out. */
Vec3 Vec3Static::XZ_Normalize(const Vec3& value) {
    return Normalize(value.XZ());
}
/** The cross product of two vectors with y left out. */
Vec3 Vec3Static::XZ_Cross(const Vec3& a, const Vec3& b) {
    return Cross(a.XZ(), b.XZ());
}
/** The larger of the two vectors in each component with y left out. */
Vec3 Vec3Static::XZ_Maximize(const Vec3& a, const Vec3& b) {
    return Maximize(a.XZ(), b.XZ());
}
/** The smaller of the two vectors in each component with y left out. */
Vec3 Vec3Static::XZ_Minimize(const Vec3& a, const Vec3& b) {
    return Minimize(a.XZ(), b.XZ());
}
/** The vector `t` of the way from `a` to `b` with y left out. */
Vec3 Vec3Static::XZ_Lerp(const Vec3& a, const Vec3& b, f32 t) {
    return Lerp(a.XZ(), b.XZ(), t);
}
/** The point `value` moved by `transform` with y left out. */
Vec3 Vec3Static::XZ_Transform(const Vec3& value, const Mtx43& transform) {
    return Transform(value.XZ(), transform);
}
/** `value` with y set to 0, turned by `transform` without its translation. */
Vec3 Vec3Static::XZ_TransformNormal(const Vec3& value, const Mtx43& transform) {
    return TransformNormal(value.XZ(), transform);
}
/** `value` with y set to 0 as a point through `transform`, divided by w. */
Vec3 Vec3Static::XZ_TransformCoord(const Vec3& value, const Mtx44& transform) {
    return TransformCoord(value.XZ(), transform);
}
/** The angle between two vectors in radians with y left out. */
f32 Vec3Static::XZ_Angle(const Vec3& a, const Vec3& b) {
    return Angle(a.XZ(), b.XZ());
}

/** The vector with x and y; the other component is 0. */
Vec3 Vec3Static::XY(f32 x, f32 y) {
    return Vec3(x, y, 0.0f);
}
/** The dot product of two vectors with z left out. */
f32 Vec3Static::XY_Dot(const Vec3& a, const Vec3& b) {
    return Dot(a.XY(), b.XY());
}
/** The distance between two points with z left out. */
f32 Vec3Static::XY_Distance(const Vec3& a, const Vec3& b) {
    return Distance(a.XY(), b.XY());
}
/** The square of the distance between two points with z left out. */
f32 Vec3Static::XY_DistanceSquared(const Vec3& a, const Vec3& b) {
    return DistanceSquared(a.XY(), b.XY());
}
/** `value` made one unit long with z left out. */
Vec3 Vec3Static::XY_Normalize(const Vec3& value) {
    return Normalize(value.XY());
}
/** The cross product of two vectors with z left out. */
Vec3 Vec3Static::XY_Cross(const Vec3& a, const Vec3& b) {
    return Cross(a.XY(), b.XY());
}
/** The larger of the two vectors in each component with z left out. */
Vec3 Vec3Static::XY_Maximize(const Vec3& a, const Vec3& b) {
    return Maximize(a.XY(), b.XY());
}
/** The smaller of the two vectors in each component with z left out. */
Vec3 Vec3Static::XY_Minimize(const Vec3& a, const Vec3& b) {
    return Minimize(a.XY(), b.XY());
}
/** The vector `t` of the way from `a` to `b` with z left out. */
Vec3 Vec3Static::XY_Lerp(const Vec3& a, const Vec3& b, f32 t) {
    return Lerp(a.XY(), b.XY(), t);
}
/** The point `value` moved by `transform` with z left out. */
Vec3 Vec3Static::XY_Transform(const Vec3& value, const Mtx43& transform) {
    return Transform(value.XY(), transform);
}
/** `value` with z set to 0, turned by `transform` without its translation. */
Vec3 Vec3Static::XY_TransformNormal(const Vec3& value, const Mtx43& transform) {
    return TransformNormal(value.XY(), transform);
}
/** `value` with z set to 0 as a point through `transform`, divided by w. */
Vec3 Vec3Static::XY_TransformCoord(const Vec3& value, const Mtx44& transform) {
    return TransformCoord(value.XY(), transform);
}
/** The angle between two vectors in radians with z left out. */
f32 Vec3Static::XY_Angle(const Vec3& a, const Vec3& b) {
    return Angle(a.XY(), b.XY());
}

/** The vector with y and z; the other component is 0. */
Vec3 Vec3Static::YZ(f32 y, f32 z) {
    return Vec3(0.0f, y, z);
}
/** The dot product of two vectors with x left out. */
f32 Vec3Static::YZ_Dot(const Vec3& a, const Vec3& b) {
    return Dot(a.YZ(), b.YZ());
}
/** The distance between two points with x left out. */
f32 Vec3Static::YZ_Distance(const Vec3& a, const Vec3& b) {
    return Distance(a.YZ(), b.YZ());
}
/** The square of the distance between two points with x left out. */
f32 Vec3Static::YZ_DistanceSquared(const Vec3& a, const Vec3& b) {
    return DistanceSquared(a.YZ(), b.YZ());
}
/** `value` made one unit long with x left out. */
Vec3 Vec3Static::YZ_Normalize(const Vec3& value) {
    return Normalize(value.YZ());
}
/** The cross product of two vectors with x left out. */
Vec3 Vec3Static::YZ_Cross(const Vec3& a, const Vec3& b) {
    return Cross(a.YZ(), b.YZ());
}
/** The larger of the two vectors in each component with x left out. */
Vec3 Vec3Static::YZ_Maximize(const Vec3& a, const Vec3& b) {
    return Maximize(a.YZ(), b.YZ());
}
/** The smaller of the two vectors in each component with x left out. */
Vec3 Vec3Static::YZ_Minimize(const Vec3& a, const Vec3& b) {
    return Minimize(a.YZ(), b.YZ());
}
/** The vector `t` of the way from `a` to `b` with x left out. */
Vec3 Vec3Static::YZ_Lerp(const Vec3& a, const Vec3& b, f32 t) {
    return Lerp(a.YZ(), b.YZ(), t);
}
/** The point `value` moved by `transform` with x left out. */
Vec3 Vec3Static::YZ_Transform(const Vec3& value, const Mtx43& transform) {
    return Transform(value.YZ(), transform);
}
/** `value` with x set to 0, turned by `transform` without its translation. */
Vec3 Vec3Static::YZ_TransformNormal(const Vec3& value, const Mtx43& transform) {
    return TransformNormal(value.YZ(), transform);
}
/** `value` with x set to 0 as a point through `transform`, divided by w. */
Vec3 Vec3Static::YZ_TransformCoord(const Vec3& value, const Mtx44& transform) {
    return TransformCoord(value.YZ(), transform);
}
/** The angle between two vectors in radians with x left out. */
f32 Vec3Static::YZ_Angle(const Vec3& a, const Vec3& b) {
    return Angle(a.YZ(), b.YZ());
}

/** The zero vector. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline)) const Vec3& Vec3Static::Zero() {
    static const Vec3 zero(nn::util::Vector3f::ConstantZero);
    return zero;
}

/** The vector with 1 in every component. */
const Vec3& Vec3Static::One() {
    static const Vec3 one(nn::util::Vector3f::ConstantOne);
    return one;
}

/** The unit vector along x. */
const Vec3& Vec3Static::UnitX() {
    static const Vec3 unitX(nn::util::Vector3f::ConstantUnitX);
    return unitX;
}

/** The unit vector along y. */
const Vec3& Vec3Static::UnitY() {
    static const Vec3 unitY(nn::util::Vector3f::ConstantUnitY);
    return unitY;
}

/** The unit vector along z. */
const Vec3& Vec3Static::UnitZ() {
    static const Vec3 unitZ(nn::util::Vector3f::ConstantUnitZ);
    return unitZ;
}

/** The dot product of two vectors. */
f32 Vec4Static::Dot(const Vec4& a, const Vec4& b) {
    return a.Dot(b);
}
/** The distance between two points. */
f32 Vec4Static::Distance(const Vec4& a, const Vec4& b) {
    return (a - b).Length();
}
/** The square of the distance between two points. */
f32 Vec4Static::DistanceSquared(const Vec4& a, const Vec4& b) {
    return (a - b).LengthSquared();
}

/** `value` made one unit long. */
Vec4 Vec4Static::Normalize(const Vec4& value) {
    f32 lengthSquared;
    return Vec4(nn::util::neon::VectorNormalize(&lengthSquared, value._v));
}

/** The larger of the two vectors in each component. */
Vec4 Vec4Static::Maximize(const Vec4& a, const Vec4& b) {
    return Vec4(vmaxq_f32(a._v, b._v));
}
/** The smaller of the two vectors in each component. */
Vec4 Vec4Static::Minimize(const Vec4& a, const Vec4& b) {
    return Vec4(vminq_f32(a._v, b._v));
}
/** The vector `t` of the way from `a` to `b`. */
Vec4 Vec4Static::Lerp(const Vec4& a, const Vec4& b, f32 t) {
    return Vec4(nn::util::neon::VectorLerp(a._v, b._v, t));
}
/** The angle between two vectors in radians. */
f32 Vec4Static::Angle(const Vec4& a, const Vec4& b) {
    return a.Angle(b);
}

/** The zero vector. */
const Vec4& Vec4Static::Zero() {
    static const Vec4 zero(nn::util::Vector4f::ConstantZero);
    return zero;
}

/** The vector with 1 in every component. */
const Vec4& Vec4Static::One() {
    static const Vec4 one(nn::util::Vector4f::ConstantOne);
    return one;
}

/** The unit vector along x. */
const Vec4& Vec4Static::UnitX() {
    static const Vec4 unitX(nn::util::Vector4f::ConstantUnitX);
    return unitX;
}

/** The unit vector along y. */
const Vec4& Vec4Static::UnitY() {
    static const Vec4 unitY(nn::util::Vector4f::ConstantUnitY);
    return unitY;
}

/** The unit vector along z. */
const Vec4& Vec4Static::UnitZ() {
    static const Vec4 unitZ(nn::util::Vector4f::ConstantUnitZ);
    return unitZ;
}

/** The unit vector along w. */
const Vec4& Vec4Static::UnitW() {
    static const Vec4 unitW(nn::util::Vector4f::ConstantUnitW);
    return unitW;
}

}  // namespace math

using math::Mtx43;
using math::Mtx44;
using math::Quat;
using math::Vec2;
using math::Vec3;
using math::Vec4;

/**
 * The script API of the value types math::Vec2, Vec3, Vec4 and their namespaces math::Vec2Static,
 * Vec3Static and Vec4Static.
 */
static as::RegisterObjectType s_TypeVec2("math", "Vec2", sizeof(Vec2), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_Vec2Construct("math", "Vec2", asFUNCTION(ConstructVec2), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2Construct2("math", "Vec2", asFUNCTION(ConstructVec2FromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2Construct3("math", "Vec2", asFUNCTION(ConstructVec2FromXY), "void f(f32 x, f32 y)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2Construct4("math", "Vec2", asFUNCTION(ConstructVec2FromVec3), "void f(const Vec3 vec3)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2Destruct("math", "Vec2", asFUNCTION(DestructVec2), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Vec2_get_x("math", "Vec2", asMETHODPR(Vec2, get_x, () const, f32), "f32 get_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_get_y("math", "Vec2", asMETHODPR(Vec2, get_y, () const, f32), "f32 get_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_set_x("math", "Vec2", asMETHODPR(Vec2, set_x, (f32), void), "void set_x(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_set_y("math", "Vec2", asMETHODPR(Vec2, set_y, (f32), void), "void set_y(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Set("math", "Vec2", asMETHODPR(Vec2, Set, (f32, f32), void), "void Set(as_f32 x, as_f32 y)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opAssign("math", "Vec2", asMETHODPR(Vec2, operator=, (const Vec2&), Vec2&), "Vec2 &opAssign(const Vec2 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opAssign2("math", "Vec2", asMETHODPR(Vec2, operator=, (const Vec3&), Vec2&), "Vec2 &opAssign(const Vec3 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opEquals("math", "Vec2", asMETHODPR(Vec2, operator==, (const Vec2&) const, bool), "bool opEquals(const Vec2 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opNeg("math", "Vec2", asMETHODPR(Vec2, operator-, () const, Vec2), "Vec2 opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opAdd("math", "Vec2", asMETHODPR(Vec2, operator+, (const Vec2&) const, Vec2), "Vec2 opAdd(const Vec2 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opSub("math", "Vec2", asMETHODPR(Vec2, operator-, (const Vec2&) const, Vec2), "Vec2 opSub(const Vec2 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opMul("math", "Vec2", asMETHODPR(Vec2, operator*, (f32) const, Vec2), "Vec2 opMul(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opDiv("math", "Vec2", asMETHODPR(Vec2, operator/, (f32) const, Vec2), "Vec2 opDiv(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opAddAssign("math", "Vec2", asMETHODPR(Vec2, operator+=, (const Vec2&), Vec2&), "Vec2 &opAddAssign(const Vec2 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opSubAssign("math", "Vec2", asMETHODPR(Vec2, operator-=, (const Vec2&), Vec2&), "Vec2 &opSubAssign(const Vec2 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opMulAssign("math", "Vec2", asMETHODPR(Vec2, operator*=, (f32), Vec2&), "Vec2 &opMulAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_opDivAssign("math", "Vec2", asMETHODPR(Vec2, operator/=, (f32), Vec2&), "Vec2 &opDivAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Normalize("math", "Vec2", asMETHODPR(Vec2, Normalize, (), bool), "bool Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Dot("math", "Vec2", asMETHODPR(Vec2, Dot, (const Vec2&) const, f32), "as_f32 Dot(const Vec2& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Cross("math", "Vec2", asMETHODPR(Vec2, Cross, (const Vec2&) const, f32), "as_f32 Cross(const Vec2& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Length("math", "Vec2", asMETHODPR(Vec2, Length, () const, f32), "as_f32 Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_LengthSquared("math", "Vec2", asMETHODPR(Vec2, LengthSquared, () const, f32), "as_f32 LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2_Angle("math", "Vec2", asMETHODPR(Vec2, Angle, (const Vec2&) const, f32), "as_f32 Angle(const Vec2& v) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Dot("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Dot, (const Vec2&, const Vec2&), f32), "as_f32 Dot(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Cross("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Cross, (const Vec2&, const Vec2&), f32), "as_f32 Cross(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Distance("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Distance, (const Vec2&, const Vec2&), f32), "as_f32 Distance(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_DistanceSquared("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::DistanceSquared, (const Vec2&, const Vec2&), f32), "as_f32 DistanceSquared(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Normalize("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Normalize, (const Vec2&), Vec2), "Vec2 Normalize(const Vec2& value)");
static as::RegisterGlobalFunction s_Maximize("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Maximize, (const Vec2&, const Vec2&), Vec2), "Vec2 Maximize(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Minimize("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Minimize, (const Vec2&, const Vec2&), Vec2), "Vec2 Minimize(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Lerp("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Lerp, (const Vec2&, const Vec2&, f32), Vec2), "Vec2 Lerp(const Vec2& a, const Vec2& b, as_f32 t)");
static as::RegisterGlobalFunction s_Rotate("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Rotate, (const Vec2&, f32), Vec2), "Vec2 Rotate(const Vec2& value, const as_f32 rotation)");
static as::RegisterGlobalFunction s_Angle("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Angle, (const Vec2&, const Vec2&), f32), "as_f32 Angle(const Vec2& a, const Vec2& b)");
static as::RegisterGlobalFunction s_Zero("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::Zero, (), const Vec2&), "const Vec2& Zero()");
static as::RegisterGlobalFunction s_One("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::One, (), const Vec2&), "const Vec2& One()");
static as::RegisterGlobalFunction s_UnitX("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::UnitX, (), const Vec2&), "const Vec2& UnitX()");
static as::RegisterGlobalFunction s_UnitY("math::Vec2Static", asFUNCTIONPR(math::Vec2Static::UnitY, (), const Vec2&), "const Vec2& UnitY()");
static as::RegisterObjectType s_TypeVec3("math", "Vec3", sizeof(Vec3), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_Vec3Construct("math", "Vec3", asFUNCTION(ConstructVec3), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3Construct2("math", "Vec3", asFUNCTION(ConstructVec3FromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3Construct3("math", "Vec3", asFUNCTION(ConstructVec3FromXYZ), "void f(f32 x, f32 y, f32 z)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3Construct4("math", "Vec3", asFUNCTION(ConstructVec3FromVec2), "void f(const Vec2 vec2)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3Destruct("math", "Vec3", asFUNCTION(DestructVec3), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Vec3_get_x("math", "Vec3", asMETHODPR(Vec3, get_x, () const, f32), "f32 get_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_get_y("math", "Vec3", asMETHODPR(Vec3, get_y, () const, f32), "f32 get_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_get_z("math", "Vec3", asMETHODPR(Vec3, get_z, () const, f32), "f32 get_z() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_set_x("math", "Vec3", asMETHODPR(Vec3, set_x, (f32), void), "void set_x(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_set_y("math", "Vec3", asMETHODPR(Vec3, set_y, (f32), void), "void set_y(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_set_z("math", "Vec3", asMETHODPR(Vec3, set_z, (f32), void), "void set_z(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Set("math", "Vec3", asMETHODPR(Vec3, Set, (f32, f32, f32), void), "void Set(as_f32 x, as_f32 y, as_f32 z)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opAssign("math", "Vec3", asMETHODPR(Vec3, operator=, (const Vec3&), Vec3&), "Vec3 &opAssign(const Vec3 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opAssign2("math", "Vec3", asMETHODPR(Vec3, operator=, (const Vec2&), Vec3&), "Vec3 &opAssign(const Vec2 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opEquals("math", "Vec3", asMETHODPR(Vec3, operator==, (const Vec3&) const, bool), "bool opEquals(const Vec3 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opNeg("math", "Vec3", asMETHODPR(Vec3, operator-, () const, Vec3), "Vec3 opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opAdd("math", "Vec3", asMETHODPR(Vec3, operator+, (const Vec3&) const, Vec3), "Vec3 opAdd(const Vec3 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opSub("math", "Vec3", asMETHODPR(Vec3, operator-, (const Vec3&) const, Vec3), "Vec3 opSub(const Vec3 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opMul("math", "Vec3", asMETHODPR(Vec3, operator*, (f32) const, Vec3), "Vec3 opMul(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opDiv("math", "Vec3", asMETHODPR(Vec3, operator/, (f32) const, Vec3), "Vec3 opDiv(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opAddAssign("math", "Vec3", asMETHODPR(Vec3, operator+=, (const Vec3&), Vec3&), "Vec3 &opAddAssign(const Vec3 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opSubAssign("math", "Vec3", asMETHODPR(Vec3, operator-=, (const Vec3&), Vec3&), "Vec3 &opSubAssign(const Vec3 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opMulAssign("math", "Vec3", asMETHODPR(Vec3, operator*=, (f32), Vec3&), "Vec3 &opMulAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_opDivAssign("math", "Vec3", asMETHODPR(Vec3, operator/=, (f32), Vec3&), "Vec3 &opDivAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Normalize("math", "Vec3", asMETHODPR(Vec3, Normalize, (), bool), "bool Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Dot("math", "Vec3", asMETHODPR(Vec3, Dot, (const Vec3&) const, f32), "as_f32 Dot(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Cross("math", "Vec3", asMETHODPR(Vec3, Cross, (const Vec3&) const, Vec3), "Vec3 Cross(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Length("math", "Vec3", asMETHODPR(Vec3, Length, () const, f32), "as_f32 Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_LengthSquared("math", "Vec3", asMETHODPR(Vec3, LengthSquared, () const, f32), "as_f32 LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_Angle("math", "Vec3", asMETHODPR(Vec3, Angle, (const Vec3&) const, f32), "as_f32 Angle(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ("math", "Vec3", asMETHODPR(Vec3, XZ, () const, Vec3), "Vec3 XZ() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_Normalize("math", "Vec3", asMETHODPR(Vec3, XZ_Normalize, (), bool), "bool XZ_Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_Dot("math", "Vec3", asMETHODPR(Vec3, XZ_Dot, (const Vec3&) const, f32), "as_f32 XZ_Dot(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_Cross("math", "Vec3", asMETHODPR(Vec3, XZ_Cross, (const Vec3&) const, Vec3), "Vec3 XZ_Cross(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_Length("math", "Vec3", asMETHODPR(Vec3, XZ_Length, () const, f32), "as_f32 XZ_Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_LengthSquared("math", "Vec3", asMETHODPR(Vec3, XZ_LengthSquared, () const, f32), "as_f32 XZ_LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XZ_Angle("math", "Vec3", asMETHODPR(Vec3, XZ_Angle, (const Vec3&) const, f32), "as_f32 XZ_Angle(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY("math", "Vec3", asMETHODPR(Vec3, XY, () const, Vec3), "Vec3 XY() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_Normalize("math", "Vec3", asMETHODPR(Vec3, XY_Normalize, (), bool), "bool XY_Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_Dot("math", "Vec3", asMETHODPR(Vec3, XY_Dot, (const Vec3&) const, f32), "as_f32 XY_Dot(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_Cross("math", "Vec3", asMETHODPR(Vec3, XY_Cross, (const Vec3&) const, Vec3), "Vec3 XY_Cross(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_Length("math", "Vec3", asMETHODPR(Vec3, XY_Length, () const, f32), "as_f32 XY_Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_LengthSquared("math", "Vec3", asMETHODPR(Vec3, XY_LengthSquared, () const, f32), "as_f32 XY_LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_XY_Angle("math", "Vec3", asMETHODPR(Vec3, XY_Angle, (const Vec3&) const, f32), "as_f32 XY_Angle(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ("math", "Vec3", asMETHODPR(Vec3, YZ, () const, Vec3), "Vec3 YZ() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_Normalize("math", "Vec3", asMETHODPR(Vec3, YZ_Normalize, (), bool), "bool YZ_Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_Dot("math", "Vec3", asMETHODPR(Vec3, YZ_Dot, (const Vec3&) const, f32), "as_f32 YZ_Dot(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_Cross("math", "Vec3", asMETHODPR(Vec3, YZ_Cross, (const Vec3&) const, Vec3), "Vec3 YZ_Cross(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_Length("math", "Vec3", asMETHODPR(Vec3, YZ_Length, () const, f32), "as_f32 YZ_Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_LengthSquared("math", "Vec3", asMETHODPR(Vec3, YZ_LengthSquared, () const, f32), "as_f32 YZ_LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3_YZ_Angle("math", "Vec3", asMETHODPR(Vec3, YZ_Angle, (const Vec3&) const, f32), "as_f32 YZ_Angle(const Vec3& v) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Dot2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Dot, (const Vec3&, const Vec3&), f32), "as_f32 Dot(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Distance2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Distance, (const Vec3&, const Vec3&), f32), "as_f32 Distance(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_DistanceSquared2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::DistanceSquared, (const Vec3&, const Vec3&), f32), "as_f32 DistanceSquared(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Normalize2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Normalize, (const Vec3&), Vec3), "Vec3 Normalize(const Vec3& value)");
static as::RegisterGlobalFunction s_Cross2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Cross, (const Vec3&, const Vec3&), Vec3), "Vec3 Cross(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Maximize2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Maximize, (const Vec3&, const Vec3&), Vec3), "Vec3 Maximize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Minimize2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Minimize, (const Vec3&, const Vec3&), Vec3), "Vec3 Minimize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Lerp2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Lerp, (const Vec3&, const Vec3&, f32), Vec3), "Vec3 Lerp(const Vec3& a, const Vec3& b, as_f32 t)");
static as::RegisterGlobalFunction s_Rotate2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Rotate, (const Vec3&, const Quat&), Vec3), "Vec3 Rotate(const Vec3& value, const Quat &rotation)");
static as::RegisterGlobalFunction s_Rotate3("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Rotate, (const Vec3&, const Vec3&), Vec3), "Vec3 Rotate(const Vec3& value, const Vec3 &rotation)");
static as::RegisterGlobalFunction s_Transform("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Transform, (const Vec3&, const Mtx43&), Vec3), "Vec3 Transform(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_TransformNormal("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::TransformNormal, (const Vec3&, const Mtx43&), Vec3), "Vec3 TransformNormal(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_TransformCoord("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::TransformCoord, (const Vec3&, const Mtx44&), Vec3), "Vec3 TransformCoord(const Vec3& value, const Mtx44& transform)");
static as::RegisterGlobalFunction s_Angle2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Angle, (const Vec3&, const Vec3&), f32), "as_f32 Angle(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ, (f32, f32), Vec3), "Vec3 XZ(as_f32 x, as_f32 z)");
static as::RegisterGlobalFunction s_XZ_Dot("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Dot, (const Vec3&, const Vec3&), f32), "as_f32 XZ_Dot(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_Distance("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Distance, (const Vec3&, const Vec3&), f32), "as_f32 XZ_Distance(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_DistanceSquared("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_DistanceSquared, (const Vec3&, const Vec3&), f32), "as_f32 XZ_DistanceSquared(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_Normalize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Normalize, (const Vec3&), Vec3), "Vec3 XZ_Normalize(const Vec3& value)");
static as::RegisterGlobalFunction s_XZ_Cross("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Cross, (const Vec3&, const Vec3&), Vec3), "Vec3 XZ_Cross(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_Maximize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Maximize, (const Vec3&, const Vec3&), Vec3), "Vec3 XZ_Maximize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_Minimize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Minimize, (const Vec3&, const Vec3&), Vec3), "Vec3 XZ_Minimize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XZ_Lerp("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Lerp, (const Vec3&, const Vec3&, f32), Vec3), "Vec3 XZ_Lerp(const Vec3& a, const Vec3& b, as_f32 t)");
static as::RegisterGlobalFunction s_XZ_Transform("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Transform, (const Vec3&, const Mtx43&), Vec3), "Vec3 XZ_Transform(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_XZ_TransformNormal("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_TransformNormal, (const Vec3&, const Mtx43&), Vec3), "Vec3 XZ_TransformNormal(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_XZ_TransformCoord("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_TransformCoord, (const Vec3&, const Mtx44&), Vec3), "Vec3 XZ_TransformCoord(const Vec3& value, const Mtx44& transform)");
static as::RegisterGlobalFunction s_XZ_Angle("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XZ_Angle, (const Vec3&, const Vec3&), f32), "as_f32 XZ_Angle(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY, (f32, f32), Vec3), "Vec3 XY(as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_XY_Dot("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Dot, (const Vec3&, const Vec3&), f32), "as_f32 XY_Dot(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_Distance("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Distance, (const Vec3&, const Vec3&), f32), "as_f32 XY_Distance(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_DistanceSquared("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_DistanceSquared, (const Vec3&, const Vec3&), f32), "as_f32 XY_DistanceSquared(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_Normalize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Normalize, (const Vec3&), Vec3), "Vec3 XY_Normalize(const Vec3& value)");
static as::RegisterGlobalFunction s_XY_Cross("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Cross, (const Vec3&, const Vec3&), Vec3), "Vec3 XY_Cross(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_Maximize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Maximize, (const Vec3&, const Vec3&), Vec3), "Vec3 XY_Maximize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_Minimize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Minimize, (const Vec3&, const Vec3&), Vec3), "Vec3 XY_Minimize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_XY_Lerp("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Lerp, (const Vec3&, const Vec3&, f32), Vec3), "Vec3 XY_Lerp(const Vec3& a, const Vec3& b, as_f32 t)");
static as::RegisterGlobalFunction s_XY_Transform("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Transform, (const Vec3&, const Mtx43&), Vec3), "Vec3 XY_Transform(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_XY_TransformNormal("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_TransformNormal, (const Vec3&, const Mtx43&), Vec3), "Vec3 XY_TransformNormal(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_XY_TransformCoord("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_TransformCoord, (const Vec3&, const Mtx44&), Vec3), "Vec3 XY_TransformCoord(const Vec3& value, const Mtx44& transform)");
static as::RegisterGlobalFunction s_XY_Angle("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::XY_Angle, (const Vec3&, const Vec3&), f32), "as_f32 XY_Angle(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ, (f32, f32), Vec3), "Vec3 YZ(as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_YZ_Dot("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Dot, (const Vec3&, const Vec3&), f32), "as_f32 YZ_Dot(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_Distance("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Distance, (const Vec3&, const Vec3&), f32), "as_f32 YZ_Distance(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_DistanceSquared("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_DistanceSquared, (const Vec3&, const Vec3&), f32), "as_f32 YZ_DistanceSquared(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_Normalize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Normalize, (const Vec3&), Vec3), "Vec3 YZ_Normalize(const Vec3& value)");
static as::RegisterGlobalFunction s_YZ_Cross("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Cross, (const Vec3&, const Vec3&), Vec3), "Vec3 YZ_Cross(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_Maximize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Maximize, (const Vec3&, const Vec3&), Vec3), "Vec3 YZ_Maximize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_Minimize("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Minimize, (const Vec3&, const Vec3&), Vec3), "Vec3 YZ_Minimize(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_YZ_Lerp("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Lerp, (const Vec3&, const Vec3&, f32), Vec3), "Vec3 YZ_Lerp(const Vec3& a, const Vec3& b, as_f32 t)");
static as::RegisterGlobalFunction s_YZ_Transform("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Transform, (const Vec3&, const Mtx43&), Vec3), "Vec3 YZ_Transform(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_YZ_TransformNormal("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_TransformNormal, (const Vec3&, const Mtx43&), Vec3), "Vec3 YZ_TransformNormal(const Vec3& value, const Mtx43& transform)");
static as::RegisterGlobalFunction s_YZ_TransformCoord("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_TransformCoord, (const Vec3&, const Mtx44&), Vec3), "Vec3 YZ_TransformCoord(const Vec3& value, const Mtx44& transform)");
static as::RegisterGlobalFunction s_YZ_Angle("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::YZ_Angle, (const Vec3&, const Vec3&), f32), "as_f32 YZ_Angle(const Vec3& a, const Vec3& b)");
static as::RegisterGlobalFunction s_Zero2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::Zero, (), const Vec3&), "const Vec3& Zero()");
static as::RegisterGlobalFunction s_One2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::One, (), const Vec3&), "const Vec3& One()");
static as::RegisterGlobalFunction s_UnitX2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::UnitX, (), const Vec3&), "const Vec3& UnitX()");
static as::RegisterGlobalFunction s_UnitY2("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::UnitY, (), const Vec3&), "const Vec3& UnitY()");
static as::RegisterGlobalFunction s_UnitZ("math::Vec3Static", asFUNCTIONPR(math::Vec3Static::UnitZ, (), const Vec3&), "const Vec3& UnitZ()");
static as::RegisterObjectType s_TypeVec4("math", "Vec4", sizeof(Vec4), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_Vec4Construct("math", "Vec4", asFUNCTION(ConstructVec4), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec4Construct2("math", "Vec4", asFUNCTION(ConstructVec4FromArray), "void f(const f32& pv)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec4Construct3("math", "Vec4", asFUNCTION(ConstructVec4FromXYZW), "void f(f32 x, f32 y, f32 z, f32 w)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec4Destruct("math", "Vec4", asFUNCTION(DestructVec4), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Vec4_get_x("math", "Vec4", asMETHODPR(Vec4, get_x, () const, f32), "f32 get_x() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_get_y("math", "Vec4", asMETHODPR(Vec4, get_y, () const, f32), "f32 get_y() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_get_z("math", "Vec4", asMETHODPR(Vec4, get_z, () const, f32), "f32 get_z() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_get_w("math", "Vec4", asMETHODPR(Vec4, get_w, () const, f32), "f32 get_w() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_set_x("math", "Vec4", asMETHODPR(Vec4, set_x, (f32), void), "void set_x(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_set_y("math", "Vec4", asMETHODPR(Vec4, set_y, (f32), void), "void set_y(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_set_z("math", "Vec4", asMETHODPR(Vec4, set_z, (f32), void), "void set_z(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_set_w("math", "Vec4", asMETHODPR(Vec4, set_w, (f32), void), "void set_w(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_Set("math", "Vec4", asMETHODPR(Vec4, Set, (f32, f32, f32, f32), void), "void Set(as_f32 x, as_f32 y, as_f32 z, as_f32 w)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opAssign("math", "Vec4", asMETHODPR(Vec4, operator=, (const Vec4&), Vec4&), "Vec4 &opAssign(const Vec4 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opEquals("math", "Vec4", asMETHODPR(Vec4, operator==, (const Vec4&) const, bool), "bool opEquals(const Vec4 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opNeg("math", "Vec4", asMETHODPR(Vec4, operator-, () const, Vec4), "Vec4 opNeg() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opAdd("math", "Vec4", asMETHODPR(Vec4, operator+, (const Vec4&) const, Vec4), "Vec4 opAdd(const Vec4 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opSub("math", "Vec4", asMETHODPR(Vec4, operator-, (const Vec4&) const, Vec4), "Vec4 opSub(const Vec4 &) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opMul("math", "Vec4", asMETHODPR(Vec4, operator*, (f32) const, Vec4), "Vec4 opMul(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opDiv("math", "Vec4", asMETHODPR(Vec4, operator/, (f32) const, Vec4), "Vec4 opDiv(f32 f) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opAddAssign("math", "Vec4", asMETHODPR(Vec4, operator+=, (const Vec4&), Vec4&), "Vec4 &opAddAssign(const Vec4 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opSubAssign("math", "Vec4", asMETHODPR(Vec4, operator-=, (const Vec4&), Vec4&), "Vec4 &opSubAssign(const Vec4 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opMulAssign("math", "Vec4", asMETHODPR(Vec4, operator*=, (f32), Vec4&), "Vec4 &opMulAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_opDivAssign("math", "Vec4", asMETHODPR(Vec4, operator/=, (f32), Vec4&), "Vec4 &opDivAssign(f32)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_Normalize("math", "Vec4", asMETHODPR(Vec4, Normalize, (), bool), "bool Normalize()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_Dot("math", "Vec4", asMETHODPR(Vec4, Dot, (const Vec4&) const, f32), "as_f32 Dot(const Vec4& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_Length("math", "Vec4", asMETHODPR(Vec4, Length, () const, f32), "as_f32 Length() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_LengthSquared("math", "Vec4", asMETHODPR(Vec4, LengthSquared, () const, f32), "as_f32 LengthSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec4_Angle("math", "Vec4", asMETHODPR(Vec4, Angle, (const Vec4&) const, f32), "as_f32 Angle(const Vec4& v) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Dot3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Dot, (const Vec4&, const Vec4&), f32), "as_f32 Dot(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_Distance3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Distance, (const Vec4&, const Vec4&), f32), "as_f32 Distance(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_DistanceSquared3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::DistanceSquared, (const Vec4&, const Vec4&), f32), "as_f32 DistanceSquared(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_Normalize3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Normalize, (const Vec4&), Vec4), "Vec4 Normalize(const Vec4& value)");
static as::RegisterGlobalFunction s_Maximize3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Maximize, (const Vec4&, const Vec4&), Vec4), "Vec4 Maximize(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_Minimize3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Minimize, (const Vec4&, const Vec4&), Vec4), "Vec4 Minimize(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_Lerp3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Lerp, (const Vec4&, const Vec4&, f32), Vec4), "Vec4 Lerp(const Vec4& a, const Vec4& b, as_f32 t)");
static as::RegisterGlobalFunction s_Angle3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Angle, (const Vec4&, const Vec4&), f32), "as_f32 Angle(const Vec4& a, const Vec4& b)");
static as::RegisterGlobalFunction s_Zero3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::Zero, (), const Vec4&), "const Vec4& Zero()");
static as::RegisterGlobalFunction s_One3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::One, (), const Vec4&), "const Vec4& One()");
static as::RegisterGlobalFunction s_UnitX3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::UnitX, (), const Vec4&), "const Vec4& UnitX()");
static as::RegisterGlobalFunction s_UnitY3("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::UnitY, (), const Vec4&), "const Vec4& UnitY()");
static as::RegisterGlobalFunction s_UnitZ2("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::UnitZ, (), const Vec4&), "const Vec4& UnitZ()");
static as::RegisterGlobalFunction s_UnitW("math::Vec4Static", asFUNCTIONPR(math::Vec4Static::UnitW, (), const Vec4&), "const Vec4& UnitW()");
