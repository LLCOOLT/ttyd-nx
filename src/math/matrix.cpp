#include "math/matrix.h"

#include "math/quat.h"

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "nn/util/util_MatrixPerspective.h"

namespace math {

Vec3 Mtx43::get_axis_x() const { return Vec3(_m.val[0]); }
Vec3 Mtx43::get_axis_y() const { return Vec3(_m.val[1]); }
Vec3 Mtx43::get_axis_z() const { return Vec3(_m.val[2]); }
Vec3 Mtx43::get_axis_w() const { return Vec3(_m.val[3]); }
void Mtx43::set_axis_x(const Vec3& v) { _m.val[0] = v._v; }
void Mtx43::set_axis_y(const Vec3& v) { _m.val[1] = v._v; }
void Mtx43::set_axis_z(const Vec3& v) { _m.val[2] = v._v; }
void Mtx43::set_axis_w(const Vec3& v) { _m.val[3] = v._v; }

void Mtx43::Set(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& w) {
    float32x4x4_t m = {{x._v, y._v, z._v, w._v}};
    _m = m;
}

void Mtx43::SetScale(const Vec3& v) {
    const uint32x4_t maskX = {0xffffffff, 0, 0, 0};
    const uint32x4_t maskY = {0, 0xffffffff, 0, 0};
    const uint32x4_t maskZ = {0, 0, 0xffffffff, 0};
    uint32x4_t scale = vreinterpretq_u32_f32(v._v);
    _m.val[0] = vreinterpretq_f32_u32(vandq_u32(scale, maskX));
    _m.val[1] = vreinterpretq_f32_u32(vandq_u32(scale, maskY));
    _m.val[2] = vreinterpretq_f32_u32(vandq_u32(scale, maskZ));
}

void Mtx43::SetTranslate(const Vec3& v) { _m.val[3] = v._v; }

namespace {

// Byte indices for vtbl4_u8 over the four halves of two vectors (a: lanes 0-3, b: lanes 4-7),
// named after the two lanes they pick.
const uint8x8_t Shuffle04 = {0, 1, 2, 3, 16, 17, 18, 19};
const uint8x8_t Shuffle06 = {0, 1, 2, 3, 24, 25, 26, 27};
const uint8x8_t Shuffle23 = {8, 9, 10, 11, 12, 13, 14, 15};
const uint8x8_t Shuffle25 = {8, 9, 10, 11, 20, 21, 22, 23};
const uint8x8_t Shuffle41 = {16, 17, 18, 19, 4, 5, 6, 7};
const uint8x8_t Shuffle45 = {16, 17, 18, 19, 20, 21, 22, 23};
const uint8x8_t Shuffle53 = {20, 21, 22, 23, 12, 13, 14, 15};
const uint8x8_t Shuffle61 = {24, 25, 26, 27, 4, 5, 6, 7};
const uint8x8_t Shuffle73 = {28, 29, 30, 31, 12, 13, 14, 15};
const uint8x8_t Shuffle77 = {28, 29, 30, 31, 28, 29, 30, 31};
const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};

// Two lanes of the eight in `a` and `b`, picked by a byte-index table.
inline float32x2_t VectorShuffle2(float32x4_t a, float32x4_t b, uint8x8_t index) {
    uint8x8x4_t table = {{vreinterpret_u8_f32(vget_low_f32(a)), vreinterpret_u8_f32(vget_high_f32(a)),
                          vreinterpret_u8_f32(vget_low_f32(b)), vreinterpret_u8_f32(vget_high_f32(b))}};
    return vreinterpret_f32_u8(vtbl4_u8(table, index));
}

inline float32x4_t VectorShuffle(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    return vcombine_f32(VectorShuffle2(a, b, low), VectorShuffle2(a, b, high));
}

}  // namespace

void Mtx43::SetRotate(const Quat& v) {
    using namespace nn::util::neon;
    float32x4_t q = v._v;
    float32x4_t xyz = VectorMaskW(q);
    float32x2_t x0 = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x4_t yxx = vcombine_f32(vrev64_f32(vget_low_f32(xyz)), x0);
    float32x4_t zzy = VectorSwizzle(xyz, SwizzleZZ, detail::SwizzleYW);
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    yxx = vmulq_f32(yxx, yxx);
    zzy = vmulq_f32(zzy, zzy);
    yzx = vmulq_f32(yzx, xyz);
    zxy = vmulq_laneq_f32(zxy, q, 3);
    yxx = vaddq_f32(yxx, yxx);
    zzy = vaddq_f32(zzy, zzy);
    yzx = vaddq_f32(yzx, yzx);
    zxy = vaddq_f32(zxy, zxy);
    float32x4_t squares = vaddq_f32(zzy, yxx);
    float32x4_t sum = vaddq_f32(yzx, zxy);
    float32x4_t difference = vsubq_f32(yzx, zxy);
    const float32x4_t one110 = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diagonal = vsubq_f32(one110, squares);
    float32x4_t row2 = VectorShuffle(sum, difference, Shuffle25, Shuffle77);
    float32x4_t row01 = VectorShuffle(sum, difference, Shuffle06, Shuffle41);
    _m.val[0] = VectorShuffle(diagonal, row01, Shuffle04, Shuffle53);
    _m.val[1] = VectorShuffle(diagonal, row01, Shuffle61, Shuffle73);
    _m.val[2] = VectorShuffle(diagonal, row2, Shuffle45, Shuffle23);
}

// 0x71002827c4
// The rotation part from angles in radians about x, then y, then z (the SDK's
// MatrixSetRotateXyz, inlined); the translation stays.
void Mtx43::SetRotate(const Vec3& v) {
    float32x4_t s, c;
    nn::util::neon::VectorSinCosEst(&s, &c, v._v);
    f32 sx = vgetq_lane_f32(s, 0);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 sz = vgetq_lane_f32(s, 2);
    f32 cx = vgetq_lane_f32(c, 0);
    f32 cy = vgetq_lane_f32(c, 1);
    f32 cz = vgetq_lane_f32(c, 2);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t czsz = vzip_f32(cosZw, sinZw).val[0];
    float32x2_t szcz2 = vzip_f32(sinZw, cosZw).val[0];
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x2_t sinY0 = {sy, 0.0f};
    float32x2_t cosY0 = {cy, 0.0f};
    float32x2_t sinYY = {sy, sy};
    float32x2_t cosYY = {cy, cy};
    float32x4_t q = vcombine_f32(vmul_f32(sinYY, czsz), vmul_f32(cosY0, float32x2_t{1.0f, 0.0f}));
    float32x4_t row1 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, sx));
    float32x4_t row2 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
    _m.val[0] = vcombine_f32(vmul_f32(czsz, cosYY), vmul_f32(sinY0, float32x2_t{-1.0f, 0.0f}));
    _m.val[1] = row1;
    _m.val[2] = row2;
}

// 0x7100282afc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) Mtx43 Mtx43::MakeRotation(const Vec3& radian) {
    Mtx43 m;
    m._m.val[3] = nn::util::neon::VectorZero();
    m.SetRotate(radian);
    return m;
}

namespace {

inline void SetRotateAxisAngle(Mtx43& m, const Vec3& axis, f32 degree) {
    f32 radian = nn::util::DegreeToRadian(degree);
    f32 s = std::sin(radian);
    f32 c = std::cos(radian);
    f32 lengthSquared;
    float32x4_t u = nn::util::neon::VectorNormalize(&lengthSquared, axis._v);
    f32 t = 1.0f - c;
    m._m.val[3] = nn::util::neon::VectorZero();
    f32 ux = vgetq_lane_f32(u, 0);
    f32 uy = vgetq_lane_f32(u, 1);
    f32 uz = vgetq_lane_f32(u, 2);
    // Every entry first, column by column, then the three rows: the row builds and stores then end each
    // switch arm alike, so all three are sunk into the shared tail (as in main) and none is left in the arms.
    f32 m00 = c + t * (ux * ux);
    f32 m10 = t * ux * uy - s * uz;
    f32 m20 = t * ux * uz + s * uy;
    f32 m01 = t * ux * uy + s * uz;
    f32 m11 = c + t * (uy * uy);
    f32 m21 = t * uy * uz - s * ux;
    f32 m02 = t * ux * uz - s * uy;
    f32 m12 = t * uy * uz + s * ux;
    f32 m22 = c + t * (uz * uz);
    m._m.val[0] = nn::util::neon::VectorSet(m00, m01, m02);
    m._m.val[1] = nn::util::neon::VectorSet(m10, m11, m12);
    m._m.val[2] = nn::util::neon::VectorSet(m20, m21, m22);
}

}  // namespace

// 0x7100283430
// The identity, then a rotation by `degree` about the axis 'x', 'y' or 'z' (either case); any
// other axis leaves the identity.
void Mtx43::SetRotateAxis(char axis, f32 degree) {
    *this = Identity();
    switch (static_cast<u8>(axis)) {
    case 'X':
    case 'x':
        SetRotateAxisAngle(*this, Vec3(1.0f, 0.0f, 0.0f), degree);
        break;
    case 'Y':
    case 'y':
        SetRotateAxisAngle(*this, Vec3(0.0f, 1.0f, 0.0f), degree);
        break;
    case 'Z':
    case 'z':
        SetRotateAxisAngle(*this, Vec3(0.0f, 0.0f, 1.0f), degree);
        break;
    }
}

Vec3 Mtx43::Transform(const Vec3& v) const { return Vec3(nn::util::neon::VectorTransform(v._v, _m)); }

Vec3 Mtx43::TransformNormal(const Vec3& v) const { return Vec3(nn::util::neon::VectorTransformNormal(v._v, _m)); }

Mtx43& Mtx43::operator=(const Mtx43& m) {
    _m.val[0] = m._m.val[0];
    _m.val[1] = m._m.val[1];
    _m.val[2] = m._m.val[2];
    _m.val[3] = m._m.val[3];
    return *this;
}

bool Mtx43::operator==(const Mtx43& m) const {
    return get_axis_x() == m.get_axis_x() && get_axis_y() == m.get_axis_y() && get_axis_z() == m.get_axis_z() &&
           get_axis_w() == m.get_axis_w();
}

Mtx44 Mtx43::operator*(const Mtx44& m) const { return Mtx44(nn::util::neon::MatrixMultiply4x3(_m, m._m)); }

// 0x7100282cd4
Mtx43 Mtx43::LookAtRightHanded(const Vec3& position, const Vec3& target, const Vec3& upward) {
    using namespace nn::util::neon;
    float32x4_t eye = position._v;
    f32 lengthSquared;
    float32x4_t axisZ = VectorNormalize(&lengthSquared, vsubq_f32(eye, target._v));
    float32x4_t negEye = vnegq_f32(eye);
    float32x4_t axisX = VectorNormalize(&lengthSquared, VectorCross(upward._v, axisZ));
    float32x4_t axisY = VectorCross(axisZ, axisX);
    axisX = vsetq_lane_f32(vget_lane_f32(VectorDot(axisX, negEye), 1), axisX, 3);
    axisY = vsetq_lane_f32(vget_lane_f32(VectorDot(axisY, negEye), 1), axisY, 3);
    axisZ = vsetq_lane_f32(vget_lane_f32(VectorDot(axisZ, negEye), 1), axisZ, 3);
    Mtx43 m;
    MatrixTranspose4x3(&m._m, axisX, axisY, axisZ);
    return m;
}

Mtx43 Mtx43::LookToRightHanded(const Vec3& position, const Vec3& direction, const Vec3& upward) {
    return LookAtRightHanded(position, -direction + position, upward);
}

Vec4 Mtx44::get_axis_x() const { return Vec4(_m.val[0]); }
Vec4 Mtx44::get_axis_y() const { return Vec4(_m.val[1]); }
Vec4 Mtx44::get_axis_z() const { return Vec4(_m.val[2]); }
Vec4 Mtx44::get_axis_w() const { return Vec4(_m.val[3]); }
void Mtx44::set_axis_x(const Vec4& v) { _m.val[0] = v._v; }
void Mtx44::set_axis_y(const Vec4& v) { _m.val[1] = v._v; }
void Mtx44::set_axis_z(const Vec4& v) { _m.val[2] = v._v; }
void Mtx44::set_axis_w(const Vec4& v) { _m.val[3] = v._v; }

void Mtx44::Set(const Vec4& x, const Vec4& y, const Vec4& z, const Vec4& w) {
    float32x4x4_t m = {{x._v, y._v, z._v, w._v}};
    _m = m;
}

Mtx44 Mtx44::operator*(const Mtx43& m) const {
    float32x4x4_t self = _m;
    float32x4x4_t other = m._m;
    const uint32x4_t w1 = {0, 0, 0, 0x3f800000};
    other.val[3] = vreinterpretq_f32_u32(
        vorrq_u32(vreinterpretq_u32_f32(nn::util::neon::VectorMaskW(other.val[3])), w1));
    return Mtx44(nn::util::neon::MatrixMultiply4x4(self, other));
}

Mtx44 Mtx44::PerspectiveFieldOfViewRightHanded(f32 fieldOfView, f32 aspectRatio, f32 nearClip, f32 farClip) {
    float32x4x4_t m;
    nn::util::neon::MatrixPerspectiveFieldOfViewRightHanded(&m, fieldOfView, aspectRatio, nearClip, farClip);
    return Mtx44(m);
}

Vec4 Mtx44::Transform(const Vec4& v) const { return Vec4(nn::util::neon::Vector4Transform(v._v, _m)); }

Vec3 Mtx44::TransformCoord(const Vec3& v) const { return Vec3(nn::util::neon::VectorTransformCoord(v._v, _m)); }

Mtx44& Mtx44::operator=(const Mtx44& m) {
    _m.val[0] = m._m.val[0];
    _m.val[1] = m._m.val[1];
    _m.val[2] = m._m.val[2];
    _m.val[3] = m._m.val[3];
    return *this;
}

bool Mtx44::operator==(const Mtx44& m) const {
    return get_axis_x() == m.get_axis_x() && get_axis_y() == m.get_axis_y() && get_axis_z() == m.get_axis_z() &&
           get_axis_w() == m.get_axis_w();
}

}  // namespace math

// FAKE: the registration reaches Mtx43::operator*(const Mtx43&) through the GOT although the
// operator is emitted next to it: in `main` another unit refers to the inline operator too, which
// makes ThinLTO export it from the registration's unit. Which unit is not known; this reference
// stands in for it.
namespace {
__attribute__((used)) math::Mtx43 (math::Mtx43::*const sMultiply)(const math::Mtx43&) const =
    &math::Mtx43::operator*;
}  // namespace
