#pragma once

// Play policies of NintendoWare's g3d animation runtime (statically linked into main): what a
// frame controller does with a frame outside the animation's range.

#include "types.h"

namespace nn {
namespace g3d {

// Clamps the frame to [start, end] (0x71001e8b18).
f32 PlayPolicy_Onetime(f32 frame, f32 start, f32 end, void* userData);

}  // namespace g3d
}  // namespace nn
