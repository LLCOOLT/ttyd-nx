#pragma once

// The battle's key record (0x7d4 bytes per pad): the keys of the last frames that the
// battle's displays and the btl natives PadCHeckTrigger and PadCHeckNow read. The keys are
// the system's (pouch::PouchData::buttonTrigger and its neighbours) plus the stick directions
// (BTLPAD_STICK_*). BtlPadUpdate (0x7100450200) records a frame of it, after GameCube
// TTYD's BtlPad_WorkUpdate.

#include "types.h"

namespace wld {
namespace btl {

// The number of frames each history keeps.
const s32 BTL_PAD_HISTORY = 120;

struct BtlPad {
    // One frame of a controller, as the system reads it.
    struct Data {
        u32 buttons;
        s32 stickX;
        s32 stickY;
        s32 substickX;
        s32 substickY;
        s32 triggerLeft;
        s32 triggerRight;
        s32 analogA;
        s32 analogB;
    };

    // This frame and the last.
    Data m_Data[2];  // 0x0
    // The keys pressed in each of the last frames, newest first (PadCHeckTrigger reads [0]).
    u32 m_Trigger[BTL_PAD_HISTORY];  // 0x48
    // The keys repeating in each of the last frames (held ones repeat after 16 frames, then 8).
    u32 m_Repeat[BTL_PAD_HISTORY];  // 0x228
    // The keys held in each of the last frames, newest first (PadCHeckNow reads [0]).
    u32 m_Hold[BTL_PAD_HISTORY];  // 0x408
    // The keys let go of (only [0] is written).
    u32 m_Up[BTL_PAD_HISTORY];  // 0x5e8
    // 0 while nothing is held, 1 until the first repeat, 2 after it.
    s32 m_RepeatState;  // 0x7c8
    f32 m_RepeatTime;   // 0x7cc
    // The field clock's steps not yet turned into history entries.
    f32 m_FrameTime;  // 0x7d0
};
static_assert(sizeof(BtlPad) == 0x7d4, "BtlPad layout");

// Records this frame of controller `chan` in `pad`; the histories move on one entry for each whole
// frame of the field clock (0x7100450200). A free function: main's stores to the pad's first 8 bytes
// make it read g_PouchData again, which a member's `this` (dereferenceable) would not.
void BtlPadUpdate(BtlPad* pad, s32 chan);

// The number of pads: an assumption (two fit before the next global the code reaches,
// 0x7102559000; only pad 0 is read).
const s32 BTL_PAD_MAX = 4;

// The pads (0x7102557c50), indexed by the pad number of PadCHeckTrigger. Hidden: main reaches
// them directly from the battle units and displays.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) BtlPad g_BtlPads[BTL_PAD_MAX];

// The keys of pad `pad` pressed this frame (after GameCube TTYD's BattlePadGetTrigger).
// FAKE: not in main, which inlines it everywhere.
__attribute__((visibility("hidden"))) u32 BtlPadGetTrigger(s32 pad);

// Which of `keys` are held on pad 0 this frame (after GameCube TTYD's BattlePadCheckNow).
// FAKE: not in main, which inlines it everywhere.
__attribute__((visibility("hidden"))) u32 BtlPadCheckNow(u32 keys);

// The stick tilt that counts as a direction key (0x7100ece688).
extern __attribute__((visibility("hidden"))) s32 g_BtlPadStickThreshold;

}  // namespace btl
}  // namespace wld
