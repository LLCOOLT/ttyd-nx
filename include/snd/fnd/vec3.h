#pragma once

// snd::fnd::Vec3: the sound library's 3D vector (class name from RTTI). It has a virtual
// destructor, inline, so its users inline it; its vtable is at 0x7100eca4b8.

#include "types.h"

namespace snd {
namespace fnd {

class Vec3 {
public:
    constexpr Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
    virtual ~Vec3() {}

    f32 x;
    f32 y;
    f32 z;
};

// The distances and angles of the sound library's placements, angles in degrees (0x71000971c0,
// 0x7100097180; Distance, Angle and AddPolar are in snd/fnd/math.h).
f32 CalcDistance(const Vec3& a, const Vec3& b);
f32 CalcDistance(f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2);
// The distance between two points (0x7100097180).
f32 CalcDistance(f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2);

}  // namespace fnd
}  // namespace snd
