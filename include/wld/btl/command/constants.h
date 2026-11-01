#pragma once

// The constants registered in script namespace btl::command, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace command {

const s32 ACTCLASS_JUMP = 0;
const s32 ACTCLASS_HAMMER = 1;
const s32 ACTCLASS_ITEM = 2;
const s32 ACTCLASS_MULTI_ITEM = 3;
const s32 ACTCLASS_SUPER_ACTION = 4;
const s32 ACTCLASS_OPERATION = 5;
const s32 ACTCLASS_PARTY_TECH = 6;
const s32 ACTCLASS_CHANGE_POSITION = 7;
const s32 ACTCLASS_CHANGE_PARTY = 8;
const s32 ACTCLASS_ATTACK_AUDIENCE = 9;
const s32 ACTCLASS_AUDIENCE_MOVE = 10;
const s32 ACTCLASS_AUDIENCE_LOOK = 11;
const s32 ACTCLASS_LECTURE_END = 12;

}  // namespace command
}  // namespace btl
}  // namespace wld
