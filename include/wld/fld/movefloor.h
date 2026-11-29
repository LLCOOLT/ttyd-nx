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

// Alloc takes it from g_ScriptAllocator (0x90 bytes, cleared) and fills it from the local work
// variables of the floor's script.
struct Work {
    u32 flags;                // 0x00: FLAG_*
    s32 kind;                 // 0x04 (movefloor::GetKind, MOVE_FLOOR_KIND_*)
    // The move Initialize starts: the change per millisecond and the coordinate on `axis`.
    f32 velocity;             // 0x08
    f32 value;                // 0x0c
    f32 elapsed;              // 0x10: milliseconds of the move (movefloor::IsEnd)
    u8 pad_14[0x18 - 0x14];
    // The context's clock (as::Context::m_InheritData) when Main2 last ran.
    u64 startTick;            // 0x18
    s32 mode;                 // 0x20 (movefloor::GetMode, MOVE_FLOOR_MODE_*)
    // The move of the mode's sequence Initialize starts next.
    s32 step;                 // 0x24
    // The axis the floor moves on (MOVE_FLOOR_AXIS_*), the index of start, end and moveMsec.
    s32 stage;                // 0x28
    f32 start[3];             // 0x2c
    f32 end[3];               // 0x38
    f32 pos[3];               // 0x44 (movefloor::GetPos)
    f32 prevPos[3];           // 0x50
    // The barrel's bob, added to the height, and the last frame's.
    f32 bob;                  // 0x5c
    f32 prevBob;              // 0x60
    f32 speed;                // 0x64
    s32 moveMsec[3];          // 0x68
    s32 stopMsec;             // 0x74 (movefloor::GetStopFrame)
    s32 quakeMsec;            // 0x78 (movefloor::GetQuakeFrame)
    u8 pad_7c[0x84 - 0x7c];
    f32 turnSpeed;            // 0x84 (movefloor::UpdateTurn)
    f32 turn;                 // 0x88
    u8 pad_8c[0x90 - 0x8c];
};
static_assert(sizeof(Work) == 0x90, "movefloor::Work layout");

}  // namespace movefloor
}  // namespace fld
}  // namespace wld
