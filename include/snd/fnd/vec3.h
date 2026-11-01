#pragma once

// snd::fnd::Vec3: the sound library's 3D vector (class name from RTTI). It has a virtual
// destructor, inline, so its users inline it; its vtable is at 0x7100eca4b8.

#include "types.h"

namespace snd {
namespace fnd {

class Vec3 {
public:
    Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
    virtual ~Vec3() {}

    f32 x;
    f32 y;
    f32 z;
};

}  // namespace fnd
}  // namespace snd
