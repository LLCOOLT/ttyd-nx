#pragma once

// math::Vec3 for the collision code. The math headers own the type (one float32x4_t, 16 bytes);
// until include/math/vector.h is merged, this declares the layout the collision headers need.

#include <arm_neon.h>

#include "types.h"

#if __has_include("math/vector.h")
#include "math/vector.h"
#define COLLISION_HAS_VEC3 1
#else
namespace math {

class Vec3 {
public:
    Vec3() {}
    explicit Vec3(float32x4_t v) { _v = v; }
    ~Vec3() {}

    float32x4_t _v;
};

}  // namespace math
#define COLLISION_HAS_VEC3 0
#endif
