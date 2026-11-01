#pragma once

// The HUD's free functions and state (units ui/hud_4 0x71009679fc and ui/hud/select_window). Not
// decompiled yet; names after the ui::hud natives that call them.

#include "types.h"

namespace ui {
namespace hud {

// Flashes parts of the status bar (0x710096c3a0) or its coin / star point counter (0x710096c510,
// 0x710096c5c0).
void StatusFlash(bool mario, bool party, bool fp, bool sp);
void StatusFlashCoin();
void StatusFlashStarPoint();

// Whether a collection is complete: tattles, badges, recipes (0x710099ba00, 0x710099f830,
// 0x710099fa80).
bool IsCompleteMonosiri();
bool IsCompleteBadge();
bool IsCompleteCooking();

// The status bar's state bits (0x7102604760).
const u16 STATUS_CLOSING = 0x2;
const u16 STATUS_CLOSED = 0x20;
const u16 STATUS_STATUS_ONLY = 0x2000;
extern __attribute__((visibility("hidden"))) u16 g_StatusFlags;

// The state of the HUD's window (status bar) opening (0x710255ad60; winOpen, winMarioMain).
struct WinWork {
    u16 flags;  // WIN_OPEN_DISABLED, WIN_HIDDEN
    u8 pad_2[0x24 - 0x2];
    bool openRequested;
    u8 pad_25[0x28 - 0x25];
    s32 openTimer;
};

const u16 WIN_OPEN_DISABLED = 0x1;
const u16 WIN_HIDDEN = 0x1000;
extern __attribute__((visibility("hidden"))) WinWork g_WinWork;

}  // namespace hud
}  // namespace ui
