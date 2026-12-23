#pragma once

// The constants registered in script namespace btl::ui, in the order main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace ui {

/** Break slot flags (OnBreakSlotFlag); the script registers them without `const`. */
const s32 BATTLE_BREAKSLOT_FLAG_SAC_LECTURE = 1 << 0;
const s32 BATTLE_BREAKSLOT_FLAG_BLACK_PEACH = 1 << 1;
const s32 BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2 = 1 << 2;
const s32 BATTLE_BREAKSLOT_FLAG_IN_EFFECT = 1 << 4;
const s32 BREAKSLOT_ITEM_KIND_DOKU_KINOKO = 4;
const s32 BREAKSLOT_ITEM_KIND_STAR = 2;
const s32 BREAKSLOT_ITEM_KIND_SHINE = 3;
const s32 BREAKSLOT_ITEM_KIND_FLOWER = 1;
const s32 BREAKSLOT_ITEM_KIND_KINOKO = 0;
const s32 BTLMSGTYPE_NORMAL = 0;
const s32 BTLMSGTYPE_ITEM_NAME = 1;
const s32 BTLMSGTYPE_NORMAL_AB = 7;
const s32 BTLMSGTYPE_NORMAL_PARAM = 6;

}  // namespace ui
}  // namespace btl
}  // namespace wld
