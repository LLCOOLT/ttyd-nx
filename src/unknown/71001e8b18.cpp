// The play policies of NintendoWare's g3d frame controller (0x71001e8b18-0x71001e8b98): what a
// frame outside the animation's range becomes. SDK code, kept for its two functions only.

#include "nn/g3d/g3d_AnimObj.h"

namespace nn {
namespace g3d {

// 0x71001e8b18
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData) {
    f32 result = frame < start ? start : frame;
    if (frame >= end) {
        return end;
    }
    return result;
}

// 0x71001e8b2c
f32 PlayPolicy_Loop(f32 frame, f32 start, f32 end, void* userData) {
    if (frame >= end) {
        f32 over = frame - end;
        f32 length = end - start;
        if (length == 0.0f) {
            return start;
        }
        return start + 1.0f * (over - length * (f32)(s32)(over / length));
    }
    if (frame < start) {
        f32 over = start - frame;
        f32 length = end - start;
        if (length == 0.0f) {
            return start;
        }
        return end + (-1.0f) * (over - length * (f32)(s32)(over / length));
    }
    return frame;
}

}  // namespace g3d
}  // namespace nn
