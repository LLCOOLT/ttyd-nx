#pragma once

// Angles in degrees on the XZ plane, script namespace `math`. 0 points along -Z, 90 along +X,
// 180 along +Z and 270 along -X.

#include "types.h"

namespace math {

// Direction of the vector (x, z), in [0, 360).
f32 CalcDir(f32 x, f32 z);

// Direction from (ax, az) to (bx, bz), in [0, 360).
f32 AngleABf(f32 ax, f32 az, f32 bx, f32 bz);

// Rotates (x, z) by `dir` degrees.
void RotateDir(f32& x, f32& z, f32 dir);

// `d` wrapped into [0, 360).
f32 CorrectDeg(f32 d);

// `d` relative to the camera direction `cam_d`, wrapped into [0, 360).
f32 CalcDirDir(f32 d, f32 cam_d);

// Signed difference `d2 - d1` taking the short way round, in (-180, 180].
f32 CompareAngle(f32 d1, f32 d2);

}  // namespace math
