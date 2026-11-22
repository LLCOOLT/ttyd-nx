#pragma once

// The work object of a moving floor (the script namespace `movefloor`): the pointer an
// as::Variable holds after Alloc. Only what the natives use is mapped; the names are the
// natives'.

#include "types.h"

namespace wld {
namespace fld {
namespace movefloor {

// Bits of Work::flags.
const u8 FLAG_NO_STOP = 0x1;  // no stop or quake frames (GetStopFrame, GetQuakeFrame)
const u8 FLAG_PAUSE = 0x2;    // IsPause

struct Work {
    u8 flags;                 // 0x00
    u8 pad_1[0x4 - 0x1];
    s32 kind;                 // 0x04 (movefloor::GetKind, MOVE_FLOOR_KIND_*)
    u8 pad_8[0x10 - 0x8];
    f32 elapsed;              // 0x10 (movefloor::IsEnd)
    u8 pad_14[0x20 - 0x14];
    s32 mode;                 // 0x20 (movefloor::GetMode, MOVE_FLOOR_MODE_*)
    u8 pad_24[0x28 - 0x24];
    s32 stage;                // 0x28: the move IsEnd checks
    u8 pad_2c[0x64 - 0x2c];
    f32 speed;                // 0x64
    s32 moveMsec[3];          // 0x68
    s32 stopMsec;             // 0x74 (movefloor::GetStopFrame)
    s32 quakeMsec;            // 0x78 (movefloor::GetQuakeFrame)
    u8 pad_7c[0x84 - 0x7c];
    f32 turnSpeed;            // 0x84 (movefloor::UpdateTurn)
    f32 turn;                 // 0x88
};

}  // namespace movefloor
}  // namespace fld
}  // namespace wld
