#pragma once

// System state shared by the sys natives (script namespace `sys`). Defined in a unit not
// decompiled yet.

#include "types.h"

namespace sys {

// System flags, script constants `sys::STOP`, `sys::BERO`, ...
const u32 SYSTEM_FLAG_STOP = 0x1;
const u32 SYSTEM_FLAG_BERO = 0x2;
const u32 SYSTEM_FLAG_EVENT = 0x4;
const u32 SYSTEM_FLAG_ITEMGET = 0x8;
const u32 SYSTEM_FLAG_MENU = 0x10;
const u32 SYSTEM_FLAG_PAUSE = 0x20;
const u32 SYSTEM_FLAG_DEBUG_PAUSE = 0x40;
const u32 SYSTEM_FLAG_BTL = 0x100000;
const u32 SYSTEM_FLAG_BTL_UNIT = 0x200000;

// The frame counter that `sys::GetCounter` returns (0x7102520810).
// Hidden: main reaches these directly from the natives.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) u32 g_Counter;
// Flags that are set but have no effect (0x7102520818), and the set flags (0x710252081c).
// `sys::CheckSystemFlag(f)` is `g_SystemFlags & f & ~g_SystemFlagsIgnored`.
extern __attribute__((visibility("hidden"))) u32 g_SystemFlagsIgnored;
extern __attribute__((visibility("hidden"))) u32 g_SystemFlags;

// The system flags in effect.
inline u32 GetActiveSystemFlags() { return g_SystemFlags & ~g_SystemFlagsIgnored; }

}  // namespace sys
