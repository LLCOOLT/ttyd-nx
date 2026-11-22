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
// Whether the status bar's flashing has ended (0x710096c670).
bool StatusFlashIsEnd();
// Blinks the status bar's AP gauge for `frames` frames (0x710096cc00).
void StatusAPBlink(s32 frames);
// Opens or closes the status bar in battle as its state asks (0x710096bde0).
void StatusWindowCheck();

// Sets the flag that records the AC master's pictures were seen (0x71003e1ce0).
void SetAcMasterFlag();

// Whether a collection is complete: tattles, badges, recipes (0x710099ba00, 0x710099f830,
// 0x710099fa80).
bool IsCompleteMonosiri();
bool IsCompleteBadge();
bool IsCompleteCooking();

// Whether the status bar has finished what it was doing (0x710096cd00).
bool StatusIsIdle();

// The status bar's state bits (0x7102604760).
const u16 STATUS_OPENING = 0x1;
const u16 STATUS_CLOSING = 0x2;
const u16 STATUS_OPEN_PENDING = 0x4;
const u16 STATUS_CLOSE_PENDING = 0x8;
const u16 STATUS_OPENED = 0x10;
const u16 STATUS_FORCE_OPEN = 0x40;
const u16 STATUS_FORCE_CLOSE = 0x80;
const u16 STATUS_COIN_HOLD = 0x400;
const u16 STATUS_WIN_HIDDEN = 0x1000;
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
