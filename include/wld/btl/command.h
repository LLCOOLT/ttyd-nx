#pragma once

// The battle command menu (no RTTI): the work object behind BattleWork::m_Command that the
// btl::seq and btl::command natives read. Members are named after those natives.

#include <cstddef>
#include <string>

#include "as/handle.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data
namespace unit {
class BTLUNIT;
struct UnitWork;
}  // namespace unit

// The steps of BattleWork::m_SeqMove (CommandWork::seqMove) and m_SeqAct (seqAct), as GameCube
// TTYD numbers them.
const s32 BTLSEQ_MOVE_START = 0x5000000;
const s32 BTLSEQ_MOVE_SELECT_UNIT = 0x5000008;
const s32 BTLSEQ_MOVE_ACT = 0x5000009;
const s32 BTLSEQ_MOVE_PHASE_END_CHECK = 0x500000a;
const s32 BTLSEQ_ACT_START = 0x6000000;
// BattleWork::m_SeqEnd when the battle ends, and when the countdown ran out.
const s32 BTLSEQ_END_START = 0x7000000;
const s32 BTLSEQ_END_TIME_UP = 0x7000004;
// BattleWork::m_SeqStage once the battle ends (GameCube TTYD's BATTLE_STAGE_END).
const s32 BATTLE_STAGE_END = 3;

// CommandWork::m_ActKind beyond the ACTCLASS_* menus: audience actions and the menu of the classes itself.
const s32 ACTKIND_AUDIENCE_ATTACK = 9;
const s32 ACTKIND_PRESENT_ITEM = 10;
const s32 ACTKIND_PRESENT_LOOK = 11;
const s32 ACTKIND_SPECIAL = 15;
const s32 ACTKIND_SELECT_ACT_CLASS = 16;

// The cursors of the menus (CommandWork::m_MarioActClass and the ones after it).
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
// Set with each menu opened (openRing, openWeaponList; meaning not traced).
const u32 COMMAND_FLAG_OPENED = 0x1000000;
// The tattle list is open (commandInput sets it, mainMonosiriList clears it).
const u32 COMMAND_FLAG_MONOSIRI_LIST = 0x4000000;

// A partner the command menu can switch to (makePartyTable fills them).
// A message name kept in place (CommandWork::reset clears only its first byte).
template <s32 N>
struct CommandText {
    char m_Text[N];
    operator char*() { return m_Text; }
    operator const char*() const { return m_Text; }
};

// A partner's UNITKIND_* name (CommandWork::reset assigns "UNITKIND_NULL").
struct CommandUnitKind : std::string {
    using std::string::operator=;
};

struct CommandParty {
    // The partner's UNITKIND_PARTY_* name.
    CommandUnitKind m_Kind;
    // Off for the partner out now, one away, or one with no HP left.
    bool m_Enable;  // 0x18
    u8 pad_19[0x20 - 0x19];
    // The message of its name, its icon and its help, and the two numbers the command list's
    // buttons show: the HP (the pouch's, or the unit's for the partner out now) and the max HP.
    const char* m_Name;  // 0x20
    const char* m_Icon;  // 0x28
    const char* m_Help;  // 0x30
    s32 m_Cost;                // 0x38
    s32 m_Count;               // 0x3c
};
static_assert(sizeof(CommandParty) == 0x40, "CommandParty layout");
static_assert(offsetof(CommandParty, m_Count) == 0x3c, "CommandParty layout");

// An entry of the Double and Triple Dip menu (CommandWork::m_MultiItems; makeMultiItemTable).
struct CommandMultiItem {
    bool m_Enable;
    // The message of its name ("btl_cmd_act_item" for the single item), its help and its icon.
    CommandText<0x48 - 0x1> m_Name;
    const char* m_Help;  // 0x48
    const char* m_Icon;  // 0x50
    // How many items the turn uses (1 to 3), the FP the badge costs (the command list's number),
    // and 1 when the FP or the badge's cost keeps it off.
    s32 m_Kind;     // 0x58
    s32 m_Cost;     // 0x5c
    s32 m_Disable;  // 0x60
    u8 pad_64[0x68 - 0x64];
};
static_assert(sizeof(CommandMultiItem) == 0x68, "CommandMultiItem layout");
static_assert(offsetof(CommandMultiItem, m_Disable) == 0x60, "CommandMultiItem layout");

// An entry of the ring menu (CommandWork::m_Ring).
struct CommandRingItem {
    // The ACTCLASS_* it stands for.
    s32 m_Kind;
    bool m_Enable;
    // The button's layout ("Battle_Btn_Main_01" and on).
    CommandText<0x48 - 0x5> m_Layout;
    const char* m_Icon;  // 0x48: ICON_ID_*
    // Why the entry is disabled (0: it is not; 3: the stage or a lecture keeps it off).
    s32 m_Disable;  // 0x50
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(CommandRingItem) == 0x58, "CommandRingItem layout");
static_assert(offsetof(CommandRingItem, m_Disable) == 0x50, "CommandRingItem layout");

// An entry of the list of weapons the open menu offers (CommandWork::m_Weapons).
struct CommandWeapon {
    data::WEAPON* m_Weapon;
    // Whether the entry can be chosen, the message of its name and its icon (the partners'
    // MakeWeaponTable fill them from the weapon).
    bool m_Enable;            // 0x08
    CommandText<0x50 - 0x9> m_Name;   // 0x09
    const char* m_Icon;     // 0x50
    // The item's slot in the pouch (btl::unit ConsumeItem removes it from there).
    s32 m_ItemIndex;  // 0x58
    // The item the entry uses, for the item menus (btl::command GetWeaponItemId, GetFlyItem,
    // GetConsumeItem).
    CommandText<0x9c - 0x5c> m_ItemId;  // 0x5c
    // Why the entry is off (updateSelectWeaponTable: 0 when it is on, 1 or 2 when the FP, the
    // star power or the targets are short, 3 to 5 when it has no event).
    s32 m_Disable;  // 0x9c
};
static_assert(sizeof(CommandWeapon) == 0xa0, "CommandWeapon layout");
static_assert(offsetof(CommandWeapon, m_Disable) == 0x9c, "CommandWeapon layout");

// An entry of the tattle list (CommandWork::m_MonosiriList; makeMonosiriTable; btl::command
// GetMonosiriListId).
struct CommandMonosiri {
    // Whether the unit was tattled already (0 and 6 in m_Disable when not).
    bool m_Enable;
    u8 pad_1[0x4 - 0x1];
    s32 m_Disable;                // 0x04
    CommandText<0x48 - 0x8> m_Name;  // 0x08: the unit's name message
    // The unit's BTLUNIT::m_Id, 0 when it was not tattled.
    s32 m_Id;  // 0x48
    u8 pad_4c[0x50 - 0x4c];
    // The help the command list shows for it, and its icon (ICON_ID_BATTLE_MONOSIRI_OPEN or
    // _UNKNOWN).
    const char* m_Help;  // 0x50
    const char* m_Icon;  // 0x58
};
static_assert(sizeof(CommandMonosiri) == 0x60, "CommandMonosiri layout");
static_assert(offsetof(CommandMonosiri, m_Icon) == 0x58, "CommandMonosiri layout");

// The selection in a menu: the entry the cursor is on and how many there are.
struct CommandCursor {
    s32 m_Index;
    // The first entry shown (a list scrolls; openRing clears it with m_Index).
    s32 m_Top;
    s32 m_Num;
};

// An entry of the operation menu (CommandWork::m_Operations).
struct CommandOperation {
    s32 m_Kind;
    bool m_Enable;
    u8 pad_5[0x8 - 0x5];
    // Why the entry is off (0 when it is on; 3 when the unit cannot do it now).
    s32 m_Disable;  // 0x08
    // The message of its name, its icon, its help and the FP it costs (the command list's
    // buttons).
    CommandText<0x50 - 0xc> m_Name;  // 0x0c
    const char* m_Icon;    // 0x50
    const char* m_Help;    // 0x58
    s32 m_Cost;                  // 0x60
    u8 pad_64[0x68 - 0x64];
};
static_assert(sizeof(CommandOperation) == 0x68, "CommandOperation layout");
static_assert(offsetof(CommandOperation, m_Cost) == 0x60, "CommandOperation layout");

// CommandOperation::m_Kind is a seq::ACT_OPERATION_*; m_Disable when the unit cannot do it now.
const s32 OPERATION_DISABLE_NOW = 3;

// CommandWork::m_State values the ring tests: in them the moved button shows the tattle text
// (meaning partly guessed).
const s32 COMMAND_STATE_MONOSIRI_LIST = 31;
const s32 COMMAND_STATE_MONOSIRI_SELECT = 33;

class CommandWork {
public:
    // Puts the work in its starting state: every table entry, cursor and event cleared (inlined in
    // BattleWork::init, right after the new work is stored).
    inline void reset();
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

    // The levels of the battle's sequence below the turn, run each frame (after GameCube TTYD's
    // btlseqPhase, btlseqMove and btlseqAct): the phases of a turn (0x71006c3290), the moves of
    // the units in a phase (0x71006c32fc) and the act of the unit moving (0x71006c418c).
    void seqPhase();
    void seqMove();
    void seqAct();
    // Whether no unit in the order can still act this phase, only the units of kind 1 when
    // `kindOneOnly` (0x71006c3f5c; GameCube TTYD's BattlePhaseEndCheck).
    bool isPhaseEnd(bool kindOneOnly);
    // Opens the ring menu of the unit acting (0x71006cacb0).
    void openRing(s32 mode);
    // Fill m_Ring with the classes of the unit acting (0x71006c5b1c), or with the ones the action
    // command master mode allows (0x71006c7b94).
    void makeActClassTable();
    void makeACMasterActClassTable();
    // Fills m_Weapons with the weapons of class `kind` (ACTCLASS_*) and returns how many there
    // are (0x71006c6408); works out again which of them can be used (0x71006c7f98).
    s32 makeSelectWeaponTable(s32 kind);
    void updateSelectWeaponTable(s32 kind);
    // How many targets `weapon` of `unit` has; -1 when the unit cannot pay for it (0x71006c79fc).
    s32 checkWeaponTargetNum(unit::BTLUNIT* unit, data::WEAPON* weapon);
    // Samples the targets of the weapon at `index` of class `kind` into g_WeaponTargetWork
    // (0x71006c98fc).
    s32 selectWeaponDecide(s32 kind, s32 index);
    // Fill the operation menu (0x71006c8298), the partners to change to (0x71006c8918, their
    // number), the items of a Double or Triple Dip (0x71006cc3dc) and the units to tattle
    // (0x71006ca62c).
    void makeOperationTable();
    s32 makePartyTable();
    void makeMultiItemTable();
    void makeMonosiriTable();
    // Sets the attack event of the command chosen in `command` on `unit` (0x71006c9a8c; GameCube
    // TTYD's _btlcmd_SetAttackEvent). FIXME: main reads only `command` (seqAct passes this).
    void setAttackEvent(unit::BTLUNIT* unit, CommandWork* command);
    // The frames of the ring (0x71006cadd4), the partner change's list (0x71006cbcf8), the
    // multi-item list (0x71006cc9b4), a list over the ring (0x71006ccf64) and the operation list
    // (0x71006cdd7c); true (1) once the menu's state moved on.
    bool mainRing();
    bool mainSubList();
    bool mainRingList();
    bool mainSubListOverRing();
    bool mainOperationList(s32 kind);
    // The frame of the tattle list (COMMAND_STATE_MONOSIRI_SELECT, 0x7100abdf58; name
    // invented); true once the menu's state moved on.
    bool mainMonosiriList();
    // Opens the list of the weapons of class `kind` (0x71006cdc50).
    void openWeaponList(s32 kind, s32 mode);
    // The target selection starts: the unit acting takes its fighting pose (0x71006cd548), and
    // its second one (0x71006cd714).
    void startTargetSelect();
    void changeFightingPose2();
    // Waits for the menu's script event to end (0x71006cd9ec); true once it has.
    bool waitCommandEvent();

    // After GameCube TTYD's btlseqPhaseFirstProcess, BattleWaitAllActiveEvtEnd,
    // BattleWaitAllActiveEvtEnd_NoBgSetEndWait (waitAllActiveEvtEndEx with `party` false) and
    // BattleCheckConcluded (the native CheckConcluded), and the start and the frame of the
    // command input.
    void phaseFirstProcess();                          // 0x71006baa8c
    bool waitAllActiveEvtEnd(bool all);                // 0x71006baf10
    bool waitAllActiveEvtEndEx(bool all, bool party);  // 0x71006bb288
    bool checkConcluded(bool all);                     // 0x71006bb524
    // Whether the partner can change places with Mario now (0x71006b5ef4; the native
    // CheckChangePositionEnable; name invented).
    bool checkChangePositionEnable();
    void startCommandInput();                          // 0x71006b2fac
    bool commandInput();                               // 0x71006b3194
    bool isCommandEventEnd();                          // 0x71006b5584
    // What the confused `unit` does: the name of an event, or a weapon whose attack event it runs
    // (0x71006b5798; the name is a guess).
    // `withItems`: passed as true by GetAndRunConfuseActEvent, not read by the body (name invented).
    unit::UnitWork chooseConfuseAct(unit::BTLUNIT* unit, bool withItems);
    // Closes the ring, the lists and the target names, and stops the menu's event (0x71006b5404).
    void endCommandInput();
    // The set-up of the battle, its first strike and its end (GameCube TTYD's _btlseqInit,
    // _btlseqFirstAct and _btlseqEnd; 0x71006ba4b8, 0x71006bb750, 0x71006b60a8).
    void seqInit();
    void seqFirstAct();
    void seqEnd();
    // Updates the units' pinch and danger and the pinch sound's timer (0x71006ba654; the
    // sequence calls it every frame, `first` at the set-up).
    void checkPinchStatus(bool first);
    // The battle's sequence each frame by BattleWork::m_SeqStage (GameCube TTYD's
    // BattleSequenceManager, 0x71006ba418), and its turn (0x71006bd2ec, GameCube TTYD's
    // btlseqTurn; drafted in src/wld/btl/seq.cpp).
    void seqMain();
    void seqTurn();
    // The start of a turn: the turn count goes up and the turn's rules are judged (0x71006ba810;
    // name invented).
    void startTurn();

    // The menu step the command selection is in.
    s32 m_State;
    // COMMAND_FLAG_*
    u32 m_Flags;
    CommandRingItem m_Ring[6];
    CommandWeapon m_Weapons[21];
    CommandOperation m_Operations[7];
    CommandParty m_ChangeParty[8];        // 0x1210
    CommandMultiItem m_MultiItems[3];     // 0x1410
    // The tattle list, by the cursor of ACTKIND_SPECIAL (the units of the battle, up to 20).
    CommandMonosiri m_MonosiriList[20];  // 0x1548
    // The cursors of the menus: the classes' menus (Mario's, the partner's), the weapon menus by
    // ACTCLASS_*, the operation menus, the partner change. COMMAND_CURSOR_MAX of them, one after another.
    CommandCursor m_MarioActClass;      // 0x1cc8
    CommandCursor m_PartyActClass;
    CommandCursor m_JumpCursor;         // 0x1ce0
    CommandCursor m_HammerCursor;
    CommandCursor m_PartyTechCursor;
    CommandCursor m_SuperActionCursor;
    CommandCursor m_MarioOperation;     // 0x1d10
    CommandCursor m_PartyOperation;
    CommandCursor m_ChangePartyCursor;
    CommandCursor m_ItemCursor;
    CommandCursor m_MultiItemCursor;    // 0x1d40
    // The cursor of the multi-item question's message (commandInput).
    CommandCursor m_MultiItemMsgCursor;
    CommandCursor m_SpecialCursor;
    // The ACTCLASS_* menu open (ACTKIND_SELECT_ACT_CLASS: the menu of the classes).
    s32 m_ActKind;
    // The m_ActKind saved before an audience present interrupts commandInput.
    s32 m_PrevActKind;  // 0x1d68
    // The m_Kind of the operation chosen (mainSubListOverRing).
    s32 m_OperationKind;  // 0x1d6c
    // The UNITKIND_PARTY_* of the partner chosen in the partner change's list (mainSubList).
    CommandUnitKind m_ChangePartyKind;  // 0x1d70
    // The m_Kind of the multi-item entry chosen (mainRingList).
    s32 m_MultiItemKind;  // 0x1d88
    // The m_Id of the tattle list's entry chosen (mainMonosiriList).
    s32 m_MonosiriId;  // 0x1d8c
    // The menu's script event (waitCommandEvent): ended, started, and the context running it.
    bool m_EventEnded;  // 0x1d90
    u8 pad_1d91[0x1d94 - 0x1d91];
    // The cursor kept for the menu's return (DisableRestoreCommandCursor clears it, and
    // m_EventStarted, unless a multi-item use is under way).
    s32 m_RestoreCursor;  // 0x1d94
    s32 m_EventStarted;  // 0x1d98
    // Set while the ring menu stands still, cleared while it turns or opens (UIRingCommand).
    bool m_RingTurning;  // 0x1d9c
    u8 pad_1d9d[0x1da0 - 0x1d9d];
    // The ring menu's idle timer (mainRing): cleared when it opens, counts the field clock's steps
    // while no key is held.
    f32 m_RingWork;   // 0x1da0
    bool m_RingFlag;  // 0x1da4
    u8 pad_1da5[0x1da8 - 0x1da5];
    // Why the command chosen cannot be used, 1 to 6 (the btl_msg_cmderror_* messages the native
    // _get_msg returns); 0 for none.
    s32 m_CmdError;  // 0x1da8
    u8 pad_1dac[0x1db0 - 0x1dac];
    as::ContextHandle m_Event{nullptr};  // 0x1db0
    u8 pad_1dc8[0x1dd0 - 0x1dc8];
    s32 m_EndStep;         // 0x1dd0
    f32 m_EndTimer;     // 0x1dd4
    s32 m_TotalStarPoint;  // 0x1dd8
    // The star points the battle gives and the boss bonus, which the result shows
    // (ui::UIResultStarPoint).
    s32 m_ResultStarPoint;  // 0x1ddc
    s32 m_ResultBonus;      // 0x1de0
    bool m_IsLevelUp;   // 0x1de4
    u8 pad_1de5[0x1de8 - 0x1de5];
    s32 m_LvupStatusCursor; // 0x1de8
    s32 m_LvupStatusSelect; // 0x1dec
    s32 m_LvupStatusNum;  // 0x1df0
    s32 m_LvupWork1DF4;   // 0x1df4
    s32 m_LvupWork1DF8;   // 0x1df8
    s32 m_LvupConfirmCursor; // 0x1dfc
    s32 m_LvupConfirmSelect; // 0x1e00
    s32 m_LvupConfirmNum; // 0x1e04
    u32 m_LvupDispFlags;  // 0x1e08
    u8 pad_1e0c[0x1e10 - 0x1e0c];
    as::ContextHandle m_LvupEventContext;  // 0x1e10
    u8 pad_1e28[0x1e30 - 0x1e28];
    // The three stat objects of the level-up selection (layout provisional; only the flag
    // _lvup_select_obj_lvup_param_disp sets and ResetSeqEndWork's zeroing are mapped).
    struct LvupObject {
        math::Vec3 m_Pos;    // 0x00
        math::Vec3 m_Scale;  // 0x10
        u64 m_Work20 = 0;        // 0x20
        u64 m_Work28 = 0;        // 0x28
        u64 m_Work30;        // 0x30
        s32 m_ParamDisp;     // 0x38: the object shows its level-up value
        s32 m_Work3C;        // 0x3c
        s32 m_Work40;        // 0x40
        bool m_Work44;   // 0x44
        u8 pad_45[0x50 - 0x45];
    };
    LvupObject m_LvupObjects[3];              // 0x1e30
    s64 m_WinRankWork;                    // 0x1f20
    as::ContextHandle m_WinRankEventContext;  // 0x1f28
    snd::Handle m_RoomtoneSe;                 // 0x1f40
    // The time the status display waits after an act (seqAct).
    f32 m_ActWaitTime = 0.0f;  // 0x1f50
    // The frames the command input waits before the partner change is taken (the define data
    // BTL_CMD_CHANGE_TIME_MARIO or _PARTY), and whether a change was asked for.
    f32 m_ChangeTime = 0.0f;  // 0x1f54
    bool m_ChangeRequested = false;  // 0x1f58
    u8 pad_1f59[0x1f5c - 0x1f59];
    // The frames since the first act started, and again since its curtain opened (seqFirstAct).
    f32 m_FirstActTimer = 0.0f;  // 0x1f5c
};
static_assert(offsetof(CommandWork, m_MarioActClass) == 0x1cc8, "CommandWork layout");
static_assert(offsetof(CommandWork, m_SpecialCursor) ==
                  offsetof(CommandWork, m_MarioActClass) + sizeof(CommandCursor) * (COMMAND_CURSOR_MAX - 1),
              "CommandWork's cursors follow one another");
static_assert(offsetof(CommandWork, m_FirstActTimer) == 0x1f5c, "CommandWork layout");
static_assert(offsetof(CommandWork::LvupObject, m_Work44) == 0x44, "CommandWork::LvupObject layout");

// Whether the menus take input now: the menu's event started, or the ring stands still.
// FAKE: not in main, which inlines it (src/wld/btl/sub.cpp).
__attribute__((visibility("hidden"))) bool BtlIsCommandInputReady();

}  // namespace btl
}  // namespace wld
