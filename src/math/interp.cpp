#include "math/interp.h"

#include "nn/util/util_MathEst.h"

/** Value between `value1` and `value2` at `time` of `time_s` along the curve `type` (a MOVE_TYPE_*). */
f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s) {
    if (time_s == 0.0f || time_s <= time) {
        return value2;
    }
    switch (type) {
    case math::MOVE_TYPE_LINEAR:
        return (value2 - value1) * time / time_s + value1;
    case math::MOVE_TYPE_ACCEL: {
        f32 rate = time * time;
        return (value2 - value1) * rate / (time_s * time_s) + value1;
    }
    case math::MOVE_TYPE_DOUBLE_ACCEL:
        return (value2 - value1) * (time * time * time) / (time_s * time_s * time_s) + value1;
    case math::MOVE_TYPE_TRIPLE_ACCEL:
        return (value2 - value1) * (time * time * time * time) / (time_s * time_s * time_s * time_s) + value1;
    case math::MOVE_TYPE_DECEL: {
        f32 rest = time_s - time;
        return (value2 - value1) + value1 - (value2 - value1) * (rest * rest) / (time_s * time_s);
    }
    case math::MOVE_TYPE_DOUBLE_DECEL: {
        f32 rest = time_s - time;
        return (value2 - value1) + value1 - (value2 - value1) * (rest * rest * rest) / (time_s * time_s * time_s);
    }
    case math::MOVE_TYPE_TRIPLE_DECEL: {
        f32 rest = time_s - time;
        return (value2 - value1) + value1 -
               (value2 - value1) * (rest * rest * rest * rest) / (time_s * time_s * time_s * time_s);
    }
    case math::MOVE_TYPE_GEMINI: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(time / time_s * nn::util::FloatPi * 4.0f);
        return value2 - delta * c * (time_s - time) * (time_s - time) / (time_s * time_s);
    }
    case math::MOVE_TYPE_BURURUN: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(time * time / time_s * nn::util::FloatPi * 4.0f / (time_s * 15.0f / 100.0f));
        return value2 - delta * c * (time_s - time) * (time_s - time) / (time_s * time_s);
    }
    case math::MOVE_TYPE_BURURUN_DECEL: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(time * time / time_s * nn::util::FloatPi * 4.0f / (time_s * 15.0f / 100.0f));
        return value2 - delta * c * time * time / (time_s * time_s);
    }
    case math::MOVE_TYPE_BOUND: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(time * time / time_s * nn::util::FloatPi * 4.0f / (time_s * 40.0f / 100.0f));
        f32 height = c * (time_s - time) * (time_s - time) / (time_s * time_s);
        if (height < 0.0f) {
            height = -height;
        }
        return value2 - (value2 - value1) * height;
    }
    case math::MOVE_TYPE_SIN: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(nn::util::FloatPi * time / time_s);
        return delta * ((1.0f - c) * 0.5f) + value1;
    }
    case math::MOVE_TYPE_DOUBLE_SIN: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(nn::util::FloatPi * time / time_s);
        c = nn::util::CosEst(nn::util::FloatPi * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + value1;
    }
    case math::MOVE_TYPE_TRIPLE_SIN: {
        f32 delta = value2 - value1;
        f32 c = nn::util::CosEst(nn::util::FloatPi * time / time_s);
        c = nn::util::CosEst(nn::util::FloatPi * ((1.0f - c) * 0.5f));
        c = nn::util::CosEst(nn::util::FloatPi * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + value1;
    }
    case math::MOVE_TYPE_SIN_ACCEL: {
        f32 delta = value2 - value1;
        return delta * nn::util::SinEst(nn::util::FloatPi * 0.5f * time / time_s) + value1;
    }
    case math::MOVE_TYPE_SIN_DECEL: {
        f32 delta = value2 - value1;
        return delta * (1.0f - nn::util::CosEst(nn::util::FloatPi * 0.5f * time / time_s)) + value1;
    }
    case math::MOVE_TYPE_EASE_IN_OUT: {
        f32 half = (value2 - value1) * 0.5f;
        return half + value1 - half * nn::util::CosEst(nn::util::FloatPi * time / time_s);
    }
    default:
        return value1;
    }
}
