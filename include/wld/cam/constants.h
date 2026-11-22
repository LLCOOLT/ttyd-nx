#pragma once

// The constants registered in script namespace cam, in the order main stores them (.rodata).

#include "types.h"

namespace wld {
namespace cam {

// What cam::GetVectorLook returns: where a vector points, seen from the camera.
const s32 VECTOR_LOOK_NONE = 0;
const s32 VECTOR_LOOK_BACK = 1;
const s32 VECTOR_LOOK_RIGHT_BACK = 2;
const s32 VECTOR_LOOK_RIGHT = 3;
const s32 VECTOR_LOOK_RIGHT_FRONT = 4;
const s32 VECTOR_LOOK_FRONT = 5;
const s32 VECTOR_LOOK_LEFT_FRONT = 6;
const s32 VECTOR_LOOK_LEFT = 7;
const s32 VECTOR_LOOK_LEFT_BACK = 8;
const s32 VECTOR_LOOK_num = 9;

// The render sizes (registered without const).
const s32 M_FULL_RENDER_WIDTH = 1920;
const s32 M_FULL_RENDER_HEIGHT = 1080;
const s32 M_UI_RENDER_WIDTH = 1920;
const s32 M_UI_RENDER_HEIGHT = 1080;

}  // namespace cam
}  // namespace wld
