#include "math/interp.h"

namespace math {

namespace {

// The straight line from `value1` to `value2`.
inline f32 LinearValue(f32 value1, f32 value2, f32 time, f32 time_s) {
    if (time_s == 0.0f || time_s <= time) {
        return value2;
    }
    return (value2 - value1) * time / time_s + value1;
}

}  // namespace

f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s) {
    return ::intplGetValue(type, value1, value2, time, time_s);
}

f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s, f32 pow) {
    if (pow <= 0.0f) {
        return LinearValue(value1, value2, time, time_s);
    }
    f32 value = ::intplGetValue(type, value1, value2, time, time_s);
    if (pow >= 1.0f) {
        return value;
    }
    return value * pow + LinearValue(value1, value2, time, time_s) * (1.0f - pow);
}

namespace interp {

f32 Linear(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_LINEAR, 0.0f, 1.0f, time, time_s, pow); }
f32 Accel(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_ACCEL, 0.0f, 1.0f, time, time_s, pow); }
f32 DoubleAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 TripleAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 Decel(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_DECEL, 0.0f, 1.0f, time, time_s, pow); }
f32 DoubleDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 TripleDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 Gemini(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_GEMINI, 0.0f, 1.0f, time, time_s, pow); }
f32 Bururun(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_BURURUN, 0.0f, 1.0f, time, time_s, pow); }
f32 BururunDece(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_BURURUN_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 Bound(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_BOUND, 0.0f, 1.0f, time, time_s, pow); }
f32 Sin(f32 time, f32 time_s, f32 pow) { return intplGetValue(MOVE_TYPE_SIN, 0.0f, 1.0f, time, time_s, pow); }
f32 DoubleSin(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_SIN, 0.0f, 1.0f, time, time_s, pow);
}
f32 TripleSin(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_SIN, 0.0f, 1.0f, time, time_s, pow);
}
f32 SinAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_SIN_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 SinDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_SIN_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
f32 EaseInOut(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_EASE_IN_OUT, 0.0f, 1.0f, time, time_s, pow);
}

}  // namespace interp
}  // namespace math
