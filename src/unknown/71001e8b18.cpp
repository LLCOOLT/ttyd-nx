// The play policies of NintendoWare's g3d frame controller (0x71001e8b18-0x71001e8b98): what a
// frame outside the animation's range becomes. SDK code, kept for its two functions only.

#include "nn/g3d/g3d_AnimObj.h"

namespace nn {
namespace g3d {

// 0x71001e8b18
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData) {
    f32 result = start;
    if (start <= frame) {
        result = frame;
    }
    if (end <= frame) {
        result = end;
    }
    return result;
}

// 0x71001e8b2c
f32 PlayPolicy_Loop(f32 frame, f32 start, f32 end, void* userData) {
    f32 over;
    f32 sign;
    f32 base;
    if (end <= frame) {
        over = frame - end;
        sign = 1.0f;
        base = start;
    } else if (start <= frame) {
        return frame;
    } else {
        over = start - frame;
        sign = -1.0f;
        base = end;
    }
    f32 length = end - start;
    if (length == 0.0f) {
        return start;
    }
    return base + sign * (over - length * (f32)(s32)(over / length));
}

}  // namespace g3d
}  // namespace nn
