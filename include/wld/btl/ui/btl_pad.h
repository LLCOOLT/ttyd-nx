#pragma once

// The battle's key record (0x7d4 bytes per pad): the keys of the last frames that the
// battle's displays and the btl natives PadCHeckTrigger and PadCHeckNow read. The keys are
// the system's (pouch::PouchData::buttonTrigger and its neighbours) plus the stick directions
// (BTLPAD_STICK_*). Only what the battle displays read is mapped; the file that defines and
// updates it (0x7100450200) is not decompiled.

#include "types.h"

namespace wld {
namespace btl {

// The number of frames each history keeps.
const s32 BTL_PAD_HISTORY = 120;

struct BtlPad {
    u8 pad_0[0x48 - 0x0];
    // The keys pressed in each of the last frames, newest first (PadCHeckTrigger reads [0]).
    u32 m_Trigger[BTL_PAD_HISTORY];  // 0x48
    u8 pad_228[0x408 - 0x228];
    // The keys held in each of the last frames, newest first (PadCHeckNow reads [0]).
    u32 m_Hold[BTL_PAD_HISTORY];  // 0x408
    u8 pad_5e8[0x7d4 - 0x5e8];
};
static_assert(sizeof(BtlPad) == 0x7d4, "BtlPad layout");

// The number of pads: an assumption (two fit before the next global the code reaches,
// 0x7102559000; only pad 0 is read).
const s32 BTL_PAD_MAX = 2;

// The pads (0x7102557c50), indexed by the pad number of PadCHeckTrigger. Hidden: main reaches
// them directly from the battle units and displays.
extern __attribute__((visibility("hidden"))) BtlPad g_BtlPads[BTL_PAD_MAX];

}  // namespace btl
}  // namespace wld
