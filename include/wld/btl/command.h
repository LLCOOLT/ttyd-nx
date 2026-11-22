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

// An entry of the ring menu (CommandWork::m_Ring).
struct CommandRingItem {
    // The ACTCLASS_* it stands for.
    s32 m_Kind;
    u8 pad_4[0x58 - 0x4];
};

// The selection in a menu: the entry the cursor is on and how many there are.
struct CommandCursor {
    s32 m_Index;
    u8 pad_4[0x8 - 0x4];
    s32 m_Num;
};

// An entry of the operation menu (CommandWork::m_Operations).
struct CommandOperation {
    s32 m_Kind;
    bool m_Enable;
    u8 pad_5[0x68 - 0x5];
};

class CommandWork {
public:
    // Sorts the order the units act in this phase (0x71006bac0c); the natives pass -1.
    void sortPhaseMoveTable(s32 unit);

    // The menu step the command selection is in.
    s32 m_State;
    // COMMAND_FLAG_*
    u32 m_Flags;
    CommandRingItem m_Ring[6];
    u8 pad_218[0xf38 - 0x218];
    CommandOperation m_Operations[7];
    u8 pad_1210[0x1228 - 0x1210];
    CommandParty m_ChangeParty[8];
    u8 pad_1428[0x1cc8 - 0x1428];
    CommandCursor m_MarioActClass;
    CommandCursor m_PartyActClass;
    u8 pad_1ce0[0x1d10 - 0x1ce0];
    CommandCursor m_MarioOperation;
    CommandCursor m_PartyOperation;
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
