#pragma once

// The constants registered in script namespace btl::unit::mario, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

const s32 BATTLE_MARIO_JUMP_MODE_NORMAL = 0;
const s32 BATTLE_MARIO_JUMP_MODE_STEP = 1;
const s32 BATTLE_MARIO_JUMP_MODE_HIGH = 2;
const s32 BATTLE_MARIO_JUMP_MODE_VERTICAL = 3;
const s32 BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH = 4;

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
