// The play policies of NintendoWare's g3d frame controller: what a frame outside the animation's range
// becomes. SDK code, kept for its two functions only.

#include "nn/g3d/g3d_AnimObj.h"

namespace nn {
namespace g3d {

/** Clamps the frame to [start, end]. */
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData) {
    f32 result = frame < start ? start : frame;
    if (frame >= end) {
        return end;
    }
    return result;
}

/** Wraps the frame into [start, end]. */
f32 PlayPolicy_Loop(f32 frame, f32 start, f32 end, void* userData) {
    f32 over;
    f32 base;
    f32 dir;
    if (frame >= end) {
        over = frame - end;
        base = start;
        dir = 1.0f;
    } else if (frame < start) {
        over = start - frame;
        base = end;
        dir = -1.0f;
    } else {
        return frame;
    }
    f32 length = end - start;
    if (length == 0.0f) {
        return start;
    }
    over = over - length * (f32)(s32)(over / length);
    return base + dir * over;
}

}  // namespace g3d
}  // namespace nn
