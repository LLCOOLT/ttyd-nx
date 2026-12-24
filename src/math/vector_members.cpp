// The zero vector that the game's code shares, and stand-ins for uses of the vectors' inline members.
// FAKE: in the original other files, which are not known, use these members too. The pointers below stand in for those
// uses; without them the script registration in src/math/vector.cpp would refer to the members in another way.

#include "math/vector.h"

namespace {

using math::Vec2;
using math::Vec3;
using math::Vec4;

// The members that the tables name, one table for each signature.
__attribute__((used)) Vec2& (Vec2::* const sVec2Assign)(const Vec3&) = &Vec2::operator=;
__attribute__((used)) f32 (Vec2::* const sVec2Angle)(const Vec2&) const = &Vec2::Angle;

__attribute__((used)) bool (Vec3::* const sVec3Normalize[])() = {
    &Vec3::Normalize, &Vec3::XZ_Normalize, &Vec3::XY_Normalize, &Vec3::YZ_Normalize};
__attribute__((used)) f32 (Vec3::* const sVec3Binary[])(const Vec3&) const = {
    &Vec3::Angle,
    &Vec3::XZ_Dot,
    &Vec3::XZ_Angle,
    &Vec3::XY_Dot,
    &Vec3::XY_Angle,
    &Vec3::YZ_Dot,
    &Vec3::YZ_Angle
};
__attribute__((used)) Vec3 (Vec3::* const sVec3Cross[])(const Vec3&) const = { &Vec3::XZ_Cross,
                                                                               &Vec3::XY_Cross,
                                                                               &Vec3::YZ_Cross };
__attribute__((used)) f32 (Vec3::* const sVec3Unary[])() const = {
    &Vec3::XZ_Length,
    &Vec3::XZ_LengthSquared,
    &Vec3::XY_Length,
    &Vec3::XY_LengthSquared,
    &Vec3::YZ_Length,
    &Vec3::YZ_LengthSquared
};

__attribute__((used)) bool (Vec4::* const sVec4Normalize)() = &Vec4::Normalize;
__attribute__((used)) f32 (Vec4::* const sVec4Binary[])(const Vec4&) const = { &Vec4::Dot,
                                                                               &Vec4::Angle };

}  // namespace

namespace math {

/** The zero vector. Guess: the name; Vec3Static::Zero, which scripts use, does the same. */
const Vec3& Vec3::Zero() {
    static const Vec3 zero(nn::util::Vector3f::ConstantZero);
    return zero;
}

}  // namespace math
