#pragma once

// The battle command menu (no RTTI): the work object behind BattleWork::m_Command that the
// btl::seq and btl::command natives read. Members are named after those natives.

#include "types.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data

// CommandWork::m_ActKind beyond the ACTCLASS_* menus: the menu of the classes itself.
const s32 ACTKIND_SPECIAL = 15;
const s32 ACTKIND_SELECT_ACT_CLASS = 16;

// The cursors of the menus (CommandWork::m_Cursors): the classes' menus (Mario's, the
// partner's), the weapon menus by ACTCLASS_*, the operation menus, the partner change.
const s32 COMMAND_CURSOR_MARIO_ACT_CLASS = 0;
const s32 COMMAND_CURSOR_PARTY_ACT_CLASS = 1;
const s32 COMMAND_CURSOR_JUMP = 2;
const s32 COMMAND_CURSOR_HAMMER = 3;
const s32 COMMAND_CURSOR_PARTY_TECH = 4;
const s32 COMMAND_CURSOR_SUPER_ACTION = 5;
const s32 COMMAND_CURSOR_MARIO_OPERATION = 6;
const s32 COMMAND_CURSOR_PARTY_OPERATION = 7;
const s32 COMMAND_CURSOR_CHANGE_PARTY = 8;
const s32 COMMAND_CURSOR_ITEM = 9;
const s32 COMMAND_CURSOR_MULTI_ITEM = 10;
const s32 COMMAND_CURSOR_SPECIAL = 12;
const s32 COMMAND_CURSOR_MAX = 13;

// CommandWork::m_Flags.
// The ring menu is open (closeRing clears it).
const u32 COMMAND_FLAG_RING = 0x1;
// The list of the operation menu is open (closeOperationList clears it).
const u32 COMMAND_FLAG_OPERATION_LIST = 0x10;
// The list of a ring entry (items, skills) is open (closeSubList clears it).
const u32 COMMAND_FLAG_SUB_LIST = 0x100;
// A list opened over the ring with its own closing (0x71006cce6c clears it).
const u32 COMMAND_FLAG_RING_LIST = 0x20;
// A list shown with the key assignment (closeSubListAndKeyAssign clears it).
const u32 COMMAND_FLAG_KEY_ASSIGN_LIST = 0x1000;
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

// An entry of the list of weapons the open menu offers (CommandWork::m_Weapons).
struct CommandWeapon {
    data::WEAPON* m_Weapon;
    u8 pad_8[0xa0 - 0x8];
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
    // Close the ring menu (0x71006cbbb4), the list of a ring entry (0x71006cc1f8; with the ring
    // as well, 0x71006cd4ec) and the operation menu's list (0x71006ce4dc; with the ring,
    // 0x71006ce520), clearing the menu's flag.
    void closeRing();
    // End the ring menu with its closing animation, the key assignment's and the audience attack
    // button's: the button's state becomes 2 (0x71006cbaac) or 0 (0x71006cbbf4).
    void endRingKeepAttack();
    void endRing();
    void closeSubList();
    void closeSubListAndRing();
    void closeOperationList();
    void closeOperationListAndRing();
    // The same with the key assignment window closed too (0x71006cc314).
    void closeSubListAndKeyAssign();
    // Play the list's closing (its buttons slide out) for the list of a ring entry
    // (0x71006cc23c), the operation menu's list (0x71006ce404) and a list over the ring, which
    // closes the ring as well (0x71006cce6c).
    void cancelSubList();
    void cancelOperationList();
    void cancelRingList();

    // The menu step the command selection is in.
    s32 m_State;
    // COMMAND_FLAG_*
    u32 m_Flags;
    CommandRingItem m_Ring[6];
    CommandWeapon m_Weapons[21];
    CommandOperation m_Operations[7];
    u8 pad_1210[0x1228 - 0x1210];
    CommandParty m_ChangeParty[8];
    u8 pad_1428[0x1cc8 - 0x1428];
    // The cursors of the menus (COMMAND_CURSOR_*).
    union {
        CommandCursor m_Cursors[COMMAND_CURSOR_MAX];
        struct {
            CommandCursor m_MarioActClass;
            CommandCursor m_PartyActClass;
            u8 pad_1ce0[0x1d10 - 0x1ce0];
            CommandCursor m_MarioOperation;
            CommandCursor m_PartyOperation;
            s32 m_SelectChangePartyIndex;
            u8 pad_1d2c[0x1d30 - 0x1d2c];
            s32 m_SelectChangePartyNum;
            u8 pad_1d34[0x1d64 - 0x1d34];
        };
    };
    // The ACTCLASS_* menu open (ACTKIND_SELECT_ACT_CLASS: the menu of the classes).
    s32 m_ActKind;
    u8 pad_1d68[0x1de8 - 0x1d68];
    s32 m_LvupStatusCursor;
    u8 pad_1dec[0x1e08 - 0x1dec];
    u32 m_LvupDispFlags;
    u8 pad_1e0c[0x1f10 - 0x1e0c];
};

}  // namespace btl
}  // namespace wld
