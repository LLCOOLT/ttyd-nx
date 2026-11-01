#include "math/matrix.h"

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
