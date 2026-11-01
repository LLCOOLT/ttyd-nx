#pragma once

// The battle command menu (no RTTI): the work object behind BattleWork::m_Command that the
// btl::seq and btl::command natives read. Members are named after those natives.

#include "types.h"

namespace wld {
namespace btl {

// CommandWork::m_Flags.
const u32 COMMAND_FLAG_SELECT_TARGET = 0x10000;

// A partner the command menu can switch to.
struct CommandParty {
    bool m_Enable;
    u8 pad_1[0x40 - 0x1];
};

class CommandWork {
public:
    // Sorts the order the units act in this phase (0x71006bac0c); the natives pass -1.
    void sortPhaseMoveTable(s32 unit);

    // The menu step the command selection is in.
    s32 m_State;
    // COMMAND_FLAG_*
    u32 m_Flags;
    u8 pad_8[0x1228 - 0x8];
    CommandParty m_ChangeParty[8];
    u8 pad_1428[0x1cc8 - 0x1428];
    s32 m_MarioActClassCursor;
    u8 pad_1ccc[0x1cd4 - 0x1ccc];
    s32 m_PartyActClassCursor;
    u8 pad_1cd8[0x1d28 - 0x1cd8];
    s32 m_SelectChangePartyIndex;
    u8 pad_1d2c[0x1d30 - 0x1d2c];
    s32 m_SelectChangePartyNum;
    u8 pad_1d34[0x1d64 - 0x1d34];
    s32 m_ActKind;
    u8 pad_1d68[0x1de8 - 0x1d68];
    s32 m_LvupStatusCursor;
    u8 pad_1dec[0x1e08 - 0x1dec];
    u32 m_LvupDispFlags;
    u8 pad_1e0c[0x1f10 - 0x1e0c];
};

}  // namespace btl
}  // namespace wld
