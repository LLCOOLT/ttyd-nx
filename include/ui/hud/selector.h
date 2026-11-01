#pragma once

// The HUD's level-up and counter helpers (unit ui/hud/selector, 0x71009702a0).

#include "types.h"

namespace ui {
namespace hud {

// Sets Mario's level stats (0x7100970630).
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear);

}  // namespace hud
}  // namespace ui
