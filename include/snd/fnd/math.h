#pragma once

// The sound library's plane geometry on the X-Z plane, in degrees (not decompiled yet; names after
// their use by the listener and the actors).

// The sound library's small geometry helpers (names invented, see NAME_PROVENANCE.md). Angles are
// in degrees, 0 towards -z and growing towards +x, as in the game's angleABf.

#include <math.h>

#include "snd/fnd/vec3.h"
#include "types.h"

namespace snd {
namespace fnd {

// The distance from (x0, z0) to (x1, z1) (0x7100097150).
f32 CalcDistance(f32 x0, f32 z0, f32 x1, f32 z1);
// The angle of the direction from (x0, z0) to (x1, z1) (0x7100097270).
f32 CalcAngle(f32 x0, f32 z0, f32 x1, f32 z1);
// `angle` brought into [0, 360) (0x7100097210).
f32 NormalizeAngle(f32 angle);
// Rotates (x, z) by `angle` (0x7100097630).
void RotateXZ(f32 angle, f32* x, f32* z);
// The point at `radius` in the direction `angle` (0x71000974a0).
void CalcDirection(f32 radius, f32 angle, f32* x, f32* z);
// The distance on the ground plane, in space, and between two vectors (0x7100097150-0x71000971c0).
f32 Distance(f32 x0, f32 z0, f32 x1, f32 z1);
f32 Distance(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);
f32 Distance(const Vec3& a, const Vec3& b);
// `angle` brought into [0, 360) (0x7100097210).
f32 NormalizeAngle(f32 angle);
// The angle from the first point to the second (0x7100097270, 0x7100097380).
f32 Angle(f32 x0, f32 z0, f32 x1, f32 z1);
f32 Angle(const Vec3& a, const Vec3& b);
// Moves (x, z) `distance` along `angle` (0x71000974a0); rotates (x, z) by `angle` (0x7100097630).
void AddPolar(f32 distance, f32 angle, f32* x, f32* z);
void Rotate(f32 angle, f32* x, f32* z);

}  // namespace fnd
}  // namespace snd
