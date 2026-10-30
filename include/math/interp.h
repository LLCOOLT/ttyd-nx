#pragma once

// Interpolation curves: script `math::intplGetValue` and `math::interp::*`.

#include "types.h"

// Value between `value1` and `value2` at `time` of `time_s` along the curve `type` (a MOVE_TYPE_*).
// Not decompiled yet (0x7100277d10).
f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s);

namespace math {

// Curve types, registered as script constants `math::MOVE_TYPE_*`.
const s32 MOVE_TYPE_LINEAR = 0;
const s32 MOVE_TYPE_ACCEL = 1;
const s32 MOVE_TYPE_DOUBLE_ACCEL = 2;
const s32 MOVE_TYPE_TRIPLE_ACCEL = 3;
const s32 MOVE_TYPE_DECEL = 4;
const s32 MOVE_TYPE_DOUBLE_DECEL = 5;
const s32 MOVE_TYPE_TRIPLE_DECEL = 6;
const s32 MOVE_TYPE_GEMINI = 7;
const s32 MOVE_TYPE_BURURUN = 8;
const s32 MOVE_TYPE_BURURUN_DECEL = 9;
const s32 MOVE_TYPE_BOUND = 10;
const s32 MOVE_TYPE_SIN = 11;
const s32 MOVE_TYPE_DOUBLE_SIN = 12;
const s32 MOVE_TYPE_TRIPLE_SIN = 13;
const s32 MOVE_TYPE_SIN_ACCEL = 14;
const s32 MOVE_TYPE_SIN_DECEL = 15;
const s32 MOVE_TYPE_EASE_IN_OUT = 16;
const s32 MOVE_TYPEMAX = 17;

f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s);

// Blends the curve with a straight line: `pow` 1 is the pure curve, 0 the pure line.
f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s, f32 pow);

namespace interp {

// Curve values from 0 to 1.
f32 Linear(f32 time, f32 time_s, f32 pow);
f32 Accel(f32 time, f32 time_s, f32 pow);
f32 DoubleAccel(f32 time, f32 time_s, f32 pow);
f32 TripleAccel(f32 time, f32 time_s, f32 pow);
f32 Decel(f32 time, f32 time_s, f32 pow);
f32 DoubleDecel(f32 time, f32 time_s, f32 pow);
f32 TripleDecel(f32 time, f32 time_s, f32 pow);
f32 Gemini(f32 time, f32 time_s, f32 pow);
f32 Bururun(f32 time, f32 time_s, f32 pow);
f32 BururunDece(f32 time, f32 time_s, f32 pow);
f32 Bound(f32 time, f32 time_s, f32 pow);
f32 Sin(f32 time, f32 time_s, f32 pow);
f32 DoubleSin(f32 time, f32 time_s, f32 pow);
f32 TripleSin(f32 time, f32 time_s, f32 pow);
f32 SinAccel(f32 time, f32 time_s, f32 pow);
f32 SinDecel(f32 time, f32 time_s, f32 pow);
f32 EaseInOut(f32 time, f32 time_s, f32 pow);

}  // namespace interp
}  // namespace math
