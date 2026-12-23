#pragma once

// snd::fnd::Vec3: the sound library's 3D vector (class name from RTTI). It has a virtual
// destructor, inline, so its users inline it.

#include "types.h"

namespace snd {
namespace fnd {

class Vec3 {
public:
    /** Zeroes the whole object. */
    Vec3() = default;
    Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
    virtual ~Vec3() {}

    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
};

/** The distance between two points (also declared in snd/fnd/math.h with Angle and AddPolar). */
f32 Distance(const Vec3& a, const Vec3& b);
f32 Distance(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);

}  // namespace fnd
}  // namespace snd
