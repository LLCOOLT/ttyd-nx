#include "snd/fade.h"

#include "nn/util/util_MathEst.h"

namespace snd {

namespace {

// The library's own rounded constants.
const f32 PI = 3.141592f;
const f32 HALF_PI = 1.570796f;

}  // namespace

/** The value between `from` and `to` at `time` of `duration` along the curve `curve` (a Curve). */
f32 Interpolate(u32 curve, f32 from, f32 to, f32 time, f32 duration) {
    if (duration == 0.0f || duration <= time) {
        return to;
    }
    switch (curve) {
    case CURVE_LINEAR:
        return (to - from) * time / duration + from;
    case CURVE_ACCEL: {
        f32 rate = time * time;
        return (to - from) * rate / (duration * duration) + from;
    }
    case CURVE_DOUBLE_ACCEL:
        return (to - from) * (time * time * time) / (duration * duration * duration) + from;
    case CURVE_TRIPLE_ACCEL:
        return (to - from) * (time * time * time * time) / (duration * duration * duration * duration) + from;
    case CURVE_DECEL: {
        f32 rest = duration - time;
        return (to - from) + from - (to - from) * (rest * rest) / (duration * duration);
    }
    case CURVE_DOUBLE_DECEL: {
        f32 rest = duration - time;
        return (to - from) + from - (to - from) * (rest * rest * rest) / (duration * duration * duration);
    }
    case CURVE_TRIPLE_DECEL: {
        f32 rest = duration - time;
        return (to - from) + from -
               (to - from) * (rest * rest * rest * rest) / (duration * duration * duration * duration);
    }
    case CURVE_GEMINI: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time / duration * PI * 4.0f);
        return to - delta * c * (duration - time) * (duration - time) / (duration * duration);
    }
    case CURVE_BURURUN: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 15.0f / 100.0f));
        return to - delta * c * (duration - time) * (duration - time) / (duration * duration);
    }
    case CURVE_BURURUN_DECEL: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 15.0f / 100.0f));
        return to - delta * c * time * time / (duration * duration);
    }
    case CURVE_BOUND: {
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 40.0f / 100.0f));
        f32 height = c * (duration - time) * (duration - time) / (duration * duration);
        if (height < 0.0f) {
            height = -height;
        }
        return to - (to - from) * height;
    }
    case CURVE_SIN: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case CURVE_DOUBLE_SIN: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case CURVE_TRIPLE_SIN: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case CURVE_SIN_ACCEL: {
        f32 delta = to - from;
        return delta * nn::util::SinEst(time * HALF_PI / duration) + from;
    }
    case CURVE_SIN_DECEL: {
        f32 delta = to - from;
        return delta * (1.0f - nn::util::CosEst(time * HALF_PI / duration)) + from;
    }
    case CURVE_EASE_IN_OUT: {
        f32 half = (to - from) * 0.5f;
        return half + from - half * nn::util::CosEst(time * 180.0f / duration * 3.1415927f / 180.0f);
    }
    default:
        return to;
    }
}

}  // namespace snd
