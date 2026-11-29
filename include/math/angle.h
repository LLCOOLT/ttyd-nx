#pragma once

// Angles in degrees on the XZ plane, script namespace `math`. 0 points along -Z, 90 along +X,
// 180 along +Z and 270 along -X.

#include "math/vector.h"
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

// Rotates `pos` about the Y axis by `dir` degrees.
void RotateDir(Vec3& pos, f32 dir);

// Direction from `va` to `vb` on the XZ plane (0x7100286b40), and a step of `spd` in direction
// `dir` (0x7100286c60, 0x7100286dd0).
f32 AngleABf(const Vec3& va, const Vec3& vb);
void MoveDir(f32& x, f32& z, f32 spd, f32 dir);
void MoveDir(Vec3& pos, f32 spd, f32 dir);

// Direction of `v` on the XZ plane, in [0, 360) (0x7100286a30).
f32 CalcDir(const Vec3& v);
// `d` wrapped into [center - 180, center + 180) (0x7100286f90).
f32 WrapDeg(f32 d, f32 center);
// `value` with the mantissa bits below 2^(exponent + 1) cleared, toward zero (0x7100287080).
f32 TruncateToPow2(f32 value, s8 exponent);

// Script properties `float PI`, `INF` and `NaN`.
const f32 PI = 3.14159265f;
const f32 INF = __builtin_inff();
const f32 NaN = __builtin_nanf("");

// Script properties `float M_DEG2RAD`, `M_RAD2DEG`, `M_FRAME_TO_MSEC` (one 60 fps frame) and
// `M_MSEC_TO_FRAME`: read-only data of another unit (src/math/direction.cpp), reached through the
// GOT.
extern const f32 M_DEG2RAD;
extern const f32 M_RAD2DEG;
extern const f32 M_FRAME_TO_MSEC;
extern const f32 M_MSEC_TO_FRAME;

}  // namespace math
