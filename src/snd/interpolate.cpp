#include "snd/fade.h"

#include "nn/util/util_MathEst.h"

namespace snd {

namespace {

// The library's own rounded constants.
const f32 PI = 3.141592f;
const f32 HALF_PI = 1.570796f;

}  // namespace

/**
 * The interpolation between two values: `curve` picks linear, the polynomial eases and the sine
 * eases; `time` runs from 0 to `duration`.
 */
f32 Interpolate(u32 curve, f32 from, f32 to, f32 time, f32 duration) {
    if (duration == 0.0f || duration <= time) {
        return to;
    }
    switch (curve) {
    case 0:
        return (to - from) * time / duration + from;
    case 1: {
        f32 rate = time * time;
        return (to - from) * rate / (duration * duration) + from;
    }
    case 2:
        return (to - from) * (time * time * time) / (duration * duration * duration) + from;
    case 3:
        return (to - from) * (time * time * time * time) / (duration * duration * duration * duration) + from;
    case 4: {
        f32 rest = duration - time;
        return (to - from) + from - (to - from) * (rest * rest) / (duration * duration);
    }
    case 5: {
        f32 rest = duration - time;
        return (to - from) + from - (to - from) * (rest * rest * rest) / (duration * duration * duration);
    }
    case 6: {
        f32 rest = duration - time;
        return (to - from) + from -
               (to - from) * (rest * rest * rest * rest) / (duration * duration * duration * duration);
    }
    case 7: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time / duration * PI * 4.0f);
        return to - delta * c * (duration - time) * (duration - time) / (duration * duration);
    }
    case 8: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 15.0f / 100.0f));
        return to - delta * c * (duration - time) * (duration - time) / (duration * duration);
    }
    case 9: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 15.0f / 100.0f));
        return to - delta * c * time * time / (duration * duration);
    }
    case 10: {
        f32 c = nn::util::CosEst(time * time / duration * PI * 4.0f / (duration * 40.0f / 100.0f));
        f32 height = c * (duration - time) * (duration - time) / (duration * duration);
        if (height < 0.0f) {
            height = -height;
        }
        return to - (to - from) * height;
    }
    case 11: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case 12: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case 13: {
        f32 delta = to - from;
        f32 c = nn::util::CosEst(time * PI / duration);
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        c = nn::util::CosEst(PI * ((1.0f - c) * 0.5f));
        return delta * ((1.0f - c) * 0.5f) + from;
    }
    case 14: {
        f32 delta = to - from;
        return delta * nn::util::SinEst(time * HALF_PI / duration) + from;
    }
    case 15: {
        f32 delta = to - from;
        return delta * (1.0f - nn::util::CosEst(time * HALF_PI / duration)) + from;
    }
    case 16: {
        f32 half = (to - from) * 0.5f;
        return half + from - half * nn::util::CosEst(time * 180.0f / duration * 3.1415927f / 180.0f);
    }
    default:
        return to;
    }
}

}  // namespace snd
