#pragma once

// Angle helpers of the battle code.

#include <cmath>

#include "types.h"

namespace wld {
namespace btl {

/** An angle in degrees brought into [0, 360); NaN becomes 0. */
inline f32 ReviseAngle(f32 angle) {
    angle = std::fmod(angle, 360.0f);
    if (std::isnan(angle)) {
        angle = 0.0f;
    }
    if (angle < 0.0f) {
        angle += 360.0f;
        if (angle >= 360.0f) {
            angle = 0.0f;
        }
    }
    return angle;
}

}  // namespace btl
}  // namespace wld
