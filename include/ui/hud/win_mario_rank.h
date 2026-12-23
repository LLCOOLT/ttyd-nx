#pragma once

// The ranks of Mario shared by the menu and the battle's level up.

#include "types.h"

namespace ui {
namespace hud {

// A rank of Mario's: from level `level` on.
struct WinMarioRank {
    s32 level;              // 0x00: negative ends the table
    s32 rank;               // 0x04
    const char* title;      // 0x08: msg_menu_mario_name_*
    const char* rankUpMsg;  // 0x10: butai_*
};
static_assert(sizeof(WinMarioRank) == 0x18, "WinMarioRank layout");
static_assert(offsetof(WinMarioRank, rankUpMsg) == 0x10, "WinMarioRank layout");

// The table (0x7100edcb70, src/wld/btl/seq_phase.cpp).
extern const WinMarioRank g_WinMarioRanks[];

}  // namespace hud
}  // namespace ui
