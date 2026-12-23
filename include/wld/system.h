#pragma once

// The world's small helpers of unit unknown/71003fd520 (after GameCube TTYD's system.c and
// countdown.c): trigonometry in degrees, random numbers, the key state, the sequence number and
// the count-down's frame. wld::AngleABf is in wld/angle.h, qqsort in sys/qqsort.h.

#include <stddef.h>

#include "types.h"

namespace wld {

// The GameCube sequence numbers GetSeq maps the scenes to.
const s32 SEQ_LOGO = 0;       // A_Logo
const s32 SEQ_TITLE = 1;      // B_Title
const s32 SEQ_GAME = 2;       // D_Game, D_GamePlay
const s32 SEQ_MAPCHANGE = 3;  // E_StaffCredit
const s32 SEQ_GAMEOVER = 4;   // F_GameOver
const s32 SEQ_LOAD = 6;       // any other scene, or none
const s32 SEQ_BOOT = 7;       // A_Boot

// Steps the count-down of the sub natives: its slide in and out, its clock and display, and in
// the mri area the count's sounds (0x71003fd520).
void CountDownMain();
// Stops the count-down's ticking sound.
void StopCountDownSe();
// The cosine of `radian` (nn::util::CosEst; 0x71003fe8f0).
f32 CosRad(f32 radian);
// The sine and cosine of `degree` (0x71003feaf0).
void SinCosf(f32 degree, f32* outSin, f32* outCos);
// The angle of (x, y) in radians, -pi to pi (nn::util::Atan2Est; 0x71003fec70).
f32 Atan2(f32 y, f32 x);
// Moves (`x`, `z`) by `dist` towards `degree` (0 along -Z, 90 along +X; 0x71003ff030).
void MovePos(f32 dist, f32 degree, f32* x, f32* z);
// A random number from 0 to |max| - 1; 0 for 0 (0x71003ff1b0).
s32 Irand(s32 max);
// Copies this frame's buttons and sticks from the hid manager into the pouch's key state, with
// the repeat counts (hid::Manager::main; 0x71003ff880).
void MakeKey();
// Sets the bits `dirMask` in `dir` when `key` has a button of `keyMask` (the menu's direction buttons
// counted as stick directions; name invented). Main has no copy of its own: it is only seen inlined at the
// link, in ui::hud::winMain.
void SetKeyDir(u32& dir, u32 key, u32 keyMask, u32 dirMask);
// The sequence number of the scene running now (SEQ_*; 0x71003ffb40).
s32 GetSeq();
// The direction the current scene's 3D camera looks in on the XZ plane, in degrees
// (AngleABf from the eye to the target; 0x71003ffc40).
f32 GetCamDir();

// The size of each of the two node heaps' buffers (g_ScriptAllocator's and the second one's).
const size_t NODE_HEAP_SIZE = 0x200000;

// The buffer of g_ScriptAllocator (0x710254cc20). Hidden: main reaches it directly from
// wld::fld::Manager::releaseMap.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) void* g_ScriptHeap;

// How long a block of g_WorkBlocks lives.
const s32 WORK_BLOCK_FREE = 0;
const s32 WORK_BLOCK_MAP = 1;     // freed when the field releases its map (fld::Manager::releaseMap)
const s32 WORK_BLOCK_BATTLE = 2;  // freed when a battle ends (fld::StateBattle::update)
// A block of work memory a native took from mem::g_Manager (0x10 bytes): the table of 0x800 of
// them at 0x710254cc30 that the natives search for a free slot.
struct WorkBlock {
    void* ptr;
    s32 lifetime;  // WORK_BLOCK_*
};
static_assert(sizeof(WorkBlock) == 0x10, "WorkBlock layout");
const s32 WORK_BLOCK_NUM = 0x800;
extern __attribute__((visibility("hidden"))) WorkBlock g_WorkBlocks[WORK_BLOCK_NUM];

namespace base {
// Allocates the two 2 MB buffers of the node heaps and clears the work block table (0x71003ffa90).
void InitializeNodeHeaps();
}  // namespace base

}  // namespace wld
