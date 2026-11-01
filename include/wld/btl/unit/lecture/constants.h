#pragma once

// The constants registered in script namespace btl::unit::lecture, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace lecture {

const s32 BTLLECTURE_AC_MASTER_MODE_NONE = 0;
const s32 BTLLECTURE_AC_MASTER_MODE_MARIO_HAMMER = 1;
const s32 BTLLECTURE_AC_MASTER_MODE_MARIO_JUMP = 2;
const s32 BTLLECTURE_AC_MASTER_MODE_SPECIAL = 4;
const s32 BTLLECTURE_AC_MASTER_MODE_PARTY_WAZA = 8;
const s32 BTLLECTURE_AC_MASTER_MODE_GUARD = 16;
const s32 BTLLECTURE_AC_MASTER_MODE_COUNTER = 32;

}  // namespace lecture
}  // namespace unit
}  // namespace btl
}  // namespace wld
