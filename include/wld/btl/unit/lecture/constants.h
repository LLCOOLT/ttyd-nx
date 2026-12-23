#pragma once

// The constants registered in script namespace btl::unit::lecture, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace lecture {

const s32 BTLLECTURE_AC_MASTER_MODE_NONE = 0;
const s32 BTLLECTURE_AC_MASTER_MODE_MARIO_HAMMER = 1 << 0;
const s32 BTLLECTURE_AC_MASTER_MODE_MARIO_JUMP = 1 << 1;
const s32 BTLLECTURE_AC_MASTER_MODE_SPECIAL = 1 << 2;
const s32 BTLLECTURE_AC_MASTER_MODE_PARTY_WAZA = 1 << 3;
const s32 BTLLECTURE_AC_MASTER_MODE_GUARD = 1 << 4;
const s32 BTLLECTURE_AC_MASTER_MODE_COUNTER = 1 << 5;

}  // namespace lecture
}  // namespace unit
}  // namespace btl
}  // namespace wld
