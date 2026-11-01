#pragma once

// The HUD's level-up and counter helpers (unit ui/hud/selector, 0x71009702a0).

#include "types.h"

namespace ui {
namespace hud {

// Sets Mario's level stats (0x7100970630).
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear);

// Closes the open message windows showing message `msg` (0x710097a7f0), and whether none shows
// it any more (0x710097aae0). Not decompiled yet.
void CloseMessage(const char* msg);
bool IsMessageClosed(const char* msg);

}  // namespace hud
}  // namespace ui
