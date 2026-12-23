#pragma once

// The constants registered in script namespace btl::disp, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace disp {

const s32 BTL_ANMFLG_CHANGE_TRG = 1 << 0;
const s32 BTL_ANMFLG_DIRECT = 1 << 1;
const s32 BTL_ANMFLG_PERA_DIRECT = 1 << 2;
const s32 BTL_ANMFLG_DAMAGE = 1 << 3;
const s32 BTL_ANMFLG_BURNED = 1 << 4;
const s32 BTL_ANMFLG_BLACK = 1 << 5;
const s32 BTL_ANMFLG_STATUS_PAPER = 1 << 6;
const s32 BTL_ANMFLG_COMMAND = 1 << 7;
const s32 BTL_ANMFLG_CAPTURE_OUT = 1 << 8;
const s32 BTL_ANMFLG_FORCE_POSE_CHANGE = 1 << 9;

}  // namespace disp
}  // namespace btl
}  // namespace wld
