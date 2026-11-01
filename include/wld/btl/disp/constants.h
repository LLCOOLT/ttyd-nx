#pragma once

// The constants registered in script namespace btl::disp, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace disp {

const s32 BTL_ANMFLG_CHANGE_TRG = 1;
const s32 BTL_ANMFLG_DIRECT = 2;
const s32 BTL_ANMFLG_PERA_DIRECT = 4;
const s32 BTL_ANMFLG_DAMAGE = 8;
const s32 BTL_ANMFLG_BURNED = 16;
const s32 BTL_ANMFLG_BLACK = 32;
const s32 BTL_ANMFLG_STATUS_PAPER = 64;
const s32 BTL_ANMFLG_COMMAND = 128;
const s32 BTL_ANMFLG_CAPTURE_OUT = 256;
const s32 BTL_ANMFLG_FORCE_POSE_CHANGE = 512;

}  // namespace disp
}  // namespace btl
}  // namespace wld
