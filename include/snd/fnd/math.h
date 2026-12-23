#pragma once

// The sound library's small geometry helpers. Angles are
// in degrees, 0 towards -z and growing towards +x, as in the game's angleABf.

#include <math.h>

#include "snd/fnd/vec3.h"
#include "types.h"

namespace snd {
namespace fnd {

/** The distance on the ground plane, in space, and between two vectors. */
f32 Distance(f32 x0, f32 z0, f32 x1, f32 z1);
f32 Distance(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);
f32 Distance(const Vec3& a, const Vec3& b);
/** `angle` brought into [0, 360). */
f32 NormalizeAngle(f32 angle);
/** The angle from the first point to the second. */
f32 Angle(f32 x0, f32 z0, f32 x1, f32 z1);
f32 Angle(const Vec3& a, const Vec3& b);
/** Moves (x, z) `distance` along `angle`; rotates (x, z) by `angle`. */
void AddPolar(f32 distance, f32 angle, f32* x, f32* z);
void Rotate(f32 angle, f32* x, f32* z);

}  // namespace fnd
}  // namespace snd
