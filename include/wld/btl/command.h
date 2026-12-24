#pragma once

// The battle command menu (no RTTI): the work object behind BattleWork::m_Command that the
// btl::seq and btl::command natives read. Members are named after those natives.

#include <cstddef>
#include <string>

#include "as/handle.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/seq/steps.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data
namespace unit {
class BTLUNIT;
struct UnitWork;
}  // namespace unit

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
// The list of the weapons or items of a class is open.
const u32 COMMAND_FLAG_WEAPON_LIST = 0x10;
// The tactics list (m_Operations) is open.
const u32 COMMAND_FLAG_OPERATION_LIST = 0x100;
// The multi-item list (m_MultiItems) is open.
const u32 COMMAND_FLAG_MULTI_ITEM_LIST = 0x20;
// The partner change's list (m_ChangeParty) is open.
const u32 COMMAND_FLAG_CHANGE_PARTY_LIST = 0x1000;
const u32 COMMAND_FLAG_SELECT_TARGET = 0x10000;
// A menu is open (openRing and openWeaponList set it, closing the menu clears it).
const u32 COMMAND_FLAG_OPENED = 0x1000000;
// The tattle list is open (commandInput sets it, mainMonosiriList clears it).
const u32 COMMAND_FLAG_MONOSIRI_LIST = 0x4000000;

/** A message name kept in place (CommandWork::reset clears only its first byte). */
template <s32 N>
struct CommandText {
    char m_Text[N];
    operator char*() { return m_Text; }
    operator const char*() const { return m_Text; }
};

/** A partner's UNITKIND_* name (CommandWork::reset assigns "UNITKIND_NULL"). */
struct CommandUnitKind : std::string {
    using std::string::operator=;
};

/** A partner in the menu that changes partners (makePartyTable fills them). */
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

/** An entry of the Double and Triple Dip menu (CommandWork::m_MultiItems; makeMultiItemTable). */
struct CommandMultiItem {
    bool m_Enable;
    // The message of its name ("btl_cmd_act_item" for the single item), its help and its icon.
    CommandText<0x48 - 0x1> m_Name;
    const char* m_Help;  // 0x48
    const char* m_Icon;  // 0x50
    // How many items the turn uses (1 to 3), the FP the badge costs (the command list's number),
    // and COMMAND_DISABLE_NO_FP when the FP is short.
    s32 m_Kind;     // 0x58
    s32 m_Cost;     // 0x5c
    s32 m_Disable;  // 0x60
    u8 pad_64[0x68 - 0x64];
};
static_assert(sizeof(CommandMultiItem) == 0x68, "CommandMultiItem layout");
static_assert(offsetof(CommandMultiItem, m_Disable) == 0x60, "CommandMultiItem layout");

/** An entry of the ring menu (CommandWork::m_Ring). */
struct CommandRingItem {
    // The ACTCLASS_* it stands for.
    s32 m_Kind;
    bool m_Enable;
    // The button's layout ("Battle_Btn_Main_01" and on).
    CommandText<0x48 - 0x5> m_Layout;
    const char* m_Icon;  // 0x48: ICON_ID_*
    // COMMAND_DISABLE_*, 0 when it is on.
    s32 m_Disable;  // 0x50
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(CommandRingItem) == 0x58, "CommandRingItem layout");
static_assert(offsetof(CommandRingItem, m_Disable) == 0x50, "CommandRingItem layout");

/** An entry of the list of weapons the open menu offers (CommandWork::m_Weapons). */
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
    // COMMAND_DISABLE_*, 0 when it is on (updateSelectWeaponTable).
    s32 m_Disable;  // 0x9c
};
static_assert(sizeof(CommandWeapon) == 0xa0, "CommandWeapon layout");
static_assert(offsetof(CommandWeapon, m_Disable) == 0x9c, "CommandWeapon layout");

/**
 * An entry of the tattle list (CommandWork::m_MonosiriList; makeMonosiriTable; btl::command
 * GetMonosiriListId).
 */
struct CommandMonosiri {
    // Whether the unit was tattled already (else m_Disable is COMMAND_DISABLE_NO_TATTLE).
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

/** The selection in a menu: the entry the cursor is on and how many there are. */
struct CommandCursor {
    s32 m_Index;
    // The first entry shown (a list scrolls; openRing clears it with m_Index).
    s32 m_Top;
    s32 m_Num;
};

/** An entry of the operation menu (CommandWork::m_Operations). */
struct CommandOperation {
    s32 m_Kind;
    bool m_Enable;
    u8 pad_5[0x8 - 0x5];
    // COMMAND_DISABLE_*, 0 when it is on.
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

// Why an entry of the command ring or of a list is off (its m_Disable, 0 when it is on; names invented).
// CommandWork::m_CmdError takes the number, which picks the message.
const s32 COMMAND_DISABLE_NO_FP = 1;
const s32 COMMAND_DISABLE_NO_SP = 2;             // the star power is short
const s32 COMMAND_DISABLE_NOW = 3;               // the unit cannot do it now, or a tutorial keeps it off
const s32 COMMAND_DISABLE_NO_JUMP_TARGET = 4;
const s32 COMMAND_DISABLE_NO_HAMMER_TARGET = 5;
const s32 COMMAND_DISABLE_NO_TATTLE = 6;         // the enemy was not tattled yet

// CommandWork::m_State: which menu of the command input is open (CommandWork::commandInput). The *_ERROR_OPEN
// states show the message that says why an entry cannot be chosen, the *_RETURN ones go back to the list
// after it. GameCube TTYD's CMD_STATE_* has the same menus; the names are invented after it.
const s32 COMMAND_STATE_START = 0x0;  // the ring opens for the first time
const s32 COMMAND_STATE_RING_REOPEN = 0x1;  // the ring opens again after a menu
const s32 COMMAND_STATE_RING = 0x2;  // the ring (mainRing)
const s32 COMMAND_STATE_AUDIENCE_LECTURE = 0x3;  // the lesson on the X button
const s32 COMMAND_STATE_RING_ERROR_OPEN = 0x4;  // why the entry cannot be chosen
const s32 COMMAND_STATE_RING_ERROR = 0x5;
const s32 COMMAND_STATE_WEAPON_OPEN = 0x6;  // the list of attacks or items
const s32 COMMAND_STATE_WEAPON_REOPEN = 0x7;
const s32 COMMAND_STATE_WEAPON_RETURN = 0x8;  // back in the list after a message
const s32 COMMAND_STATE_WEAPON = 0x9;
const s32 COMMAND_STATE_WEAPON_ERROR_OPEN = 0xa;
const s32 COMMAND_STATE_WEAPON_ERROR = 0xb;
const s32 COMMAND_STATE_TARGET_OPEN = 0xc;  // the target of the attack
const s32 COMMAND_STATE_TARGET = 0xd;
// Asks whether to stop in the middle of a Double or Triple Dip.
const s32 COMMAND_STATE_MULTI_ITEM_CANCEL_OPEN = 0xe;
const s32 COMMAND_STATE_MULTI_ITEM_CANCEL = 0xf;
const s32 COMMAND_STATE_MULTI_ITEM_OPEN = 0x10;  // the list of one, two or three items
const s32 COMMAND_STATE_MULTI_ITEM_REOPEN = 0x11;
const s32 COMMAND_STATE_MULTI_ITEM_RETURN = 0x12;
const s32 COMMAND_STATE_MULTI_ITEM = 0x13;
const s32 COMMAND_STATE_MULTI_ITEM_ERROR_OPEN = 0x14;
const s32 COMMAND_STATE_MULTI_ITEM_ERROR = 0x15;
const s32 COMMAND_STATE_OPERATION_OPEN = 0x16;  // the operation menu (Appeal, Defend, Run Away and so on)
const s32 COMMAND_STATE_OPERATION_REOPEN = 0x17;
const s32 COMMAND_STATE_OPERATION_RETURN = 0x18;
const s32 COMMAND_STATE_OPERATION = 0x19;
const s32 COMMAND_STATE_OPERATION_ERROR_OPEN = 0x1a;
const s32 COMMAND_STATE_OPERATION_ERROR = 0x1b;
const s32 COMMAND_STATE_PARTY_OPEN = 0x1c;  // the list of partners to change to
const s32 COMMAND_STATE_PARTY_REOPEN = 0x1d;
const s32 COMMAND_STATE_PARTY = 0x1e;
const s32 COMMAND_STATE_MONOSIRI_LIST = 0x1f;  // the list of tattles opens
const s32 COMMAND_STATE_MONOSIRI_RETURN = 0x20;
const s32 COMMAND_STATE_MONOSIRI_SELECT = 0x21;
const s32 COMMAND_STATE_MONOSIRI_ERROR_OPEN = 0x22;
const s32 COMMAND_STATE_MONOSIRI_ERROR = 0x23;
const s32 COMMAND_STATE_DECIDED = 0x24;  // the command is settled

/** The battle's sequence and the command menu (BattleWork::m_Command). */
class CommandWork {
public:
    /** Puts the work in its starting state: every table entry, cursor and event cleared. */
    inline void reset();
    /** Sorts the order the units act in this phase; the natives pass -1. */
    void sortPhaseMoveTable(s32 unit);
    /** Closes the ring menu and clears its flag. */
    void closeRing();
    /**
     * End the ring menu with its closing animation, the key assignment's and the audience attack button's:
     * endRingKeepAttack's button comes back with the ring (openRing), endRing's does not.
     */
    void endRingKeepAttack();
    void endRing();
    /**
     * Close a list and clear its flag; the ones named AndRing close the ring too. closeChangePartyList clears the
     * flag of the tactics list, which the partner change is chosen from, not that of its own.
     */
    void closeChangePartyList();
    void closeOperationListAndRing();
    void closeWeaponList();
    void closeWeaponListAndRing();
    /** Closes the partner change's list, the ring and the key assignment window. */
    void endChangePartyList();
    /**
     * Play a list's closing (its buttons slide out) and clear its flag, cancelChangePartyList as
     * closeChangePartyList; cancelMultiItemList closes the ring as well.
     */
    void cancelChangePartyList();
    void cancelWeaponList();
    void cancelMultiItemList();

    /**
     * The levels of the battle's sequence below the turn, run each frame (after GameCube TTYD's btlseqPhase,
     * btlseqMove and btlseqAct): the phases of a turn, the moves of the units in a phase and the act of the
     * unit moving.
     */
    void seqPhase();
    void seqMove();
    void seqAct();
    /**
     * Whether no unit in the order can still act this phase, only the units of UNITKIND_ENEMY when `kindOneOnly`
     * (GameCube TTYD's BattlePhaseEndCheck).
     */
    bool isPhaseEnd(bool kindOneOnly);
    /** Opens the ring menu of the unit acting. */
    void openRing(s32 mode);
    /**
     * Fill m_Ring with the classes of the unit acting, or with the ones the action command master mode
     * allows.
     */
    void makeActClassTable();
    void makeACMasterActClassTable();
    /**
     * Fills m_Weapons with the weapons of class `kind` (ACTCLASS_*) and returns how many there are; works out
     * again which of them can be used.
     */
    s32 makeSelectWeaponTable(s32 kind);
    void updateSelectWeaponTable(s32 kind);
    /** How many targets `weapon` of `unit` has; -1 when the unit cannot pay for it. */
    s32 checkWeaponTargetNum(unit::BTLUNIT* unit, data::WEAPON* weapon);
    /** Samples the targets of the weapon at `index` of class `kind` into g_WeaponTargetWork. */
    s32 selectWeaponDecide(s32 kind, s32 index);
    /**
     * Fill the operation menu, the partners to change to (their number), the items of a Double or Triple Dip
     * and the units to tattle.
     */
    void makeOperationTable();
    s32 makePartyTable();
    void makeMultiItemTable();
    void makeMonosiriTable();
    /**
     * Sets the attack event of the command chosen in `command` on `unit` (GameCube TTYD's
     * _btlcmd_SetAttackEvent).
     */
    void setAttackEvent(unit::BTLUNIT* unit, CommandWork* command);
    /**
     * The frames of the ring, the partner change's list, the multi-item list, the tactics list and the list of
     * the weapons or items of class `kind`; true (1) once the menu's state moved on.
     */
    bool mainRing();
    bool mainChangePartyList();
    bool mainMultiItemList();
    bool mainOperationList();
    bool mainWeaponList(s32 kind);
    /**
     * The frame of the tattle list (COMMAND_STATE_MONOSIRI_SELECT; name invented); true once the menu's state
     * moved on.
     */
    bool mainMonosiriList();
    /** Opens the list of the weapons of class `kind`. */
    void openWeaponList(s32 kind, s32 mode);
    /** The target selection starts: the unit acting takes its fighting pose, and its second one. */
    void startTargetSelect();
    void changeFightingPose2();
    /** Waits for the menu's script event to end; true once it has. */
    bool waitCommandEvent();

    /**
     * After GameCube TTYD's btlseqPhaseFirstProcess, BattleWaitAllActiveEvtEnd,
     * BattleWaitAllActiveEvtEnd_NoBgSetEndWait (waitAllActiveEvtEndEx with `party` false) and
     * BattleCheckConcluded (the native CheckConcluded), and the start and the frame of the
     * command input.
     */
    void phaseFirstProcess();
    bool waitAllActiveEvtEnd(bool all);
    bool waitAllActiveEvtEndEx(bool all, bool party);
    bool checkConcluded(bool all);
    /**
     * Whether the partner can change places with Mario now (the native CheckChangePositionEnable; name
     * invented).
     */
    bool checkChangePositionEnable();
    void startCommandInput();
    bool commandInput();
    /** Starts an attack on the audience when X is pressed while a member is about to throw something. */
    bool startAudienceAttack();
    /**
     * What the confused `unit` does: the name of an event, or a weapon whose attack event it runs (the name
     * is a guess). `withItems`: passed as true by GetAndRunConfuseActEvent, not read by the body (name
     * invented).
     */
    unit::UnitWork chooseConfuseAct(unit::BTLUNIT* unit, bool withItems);
    /** Closes the ring, the lists and the target names, and stops the menu's event. */
    void endCommandInput();
    /**
     * The set-up of the battle, its first strike and its end (GameCube TTYD's _btlseqInit, _btlseqFirstAct
     * and _btlseqEnd).
     */
    void seqInit();
    void seqFirstAct();
    void seqEnd();
    /**
     * Updates the units' pinch and danger and the pinch sound's timer (the sequence calls it every frame,
     * `first` at the set-up).
     */
    void checkPinchStatus(bool first);
    /**
     * The battle's sequence each frame by BattleWork::m_SeqStage (GameCube TTYD's BattleSequenceManager), and
     * its turn (GameCube TTYD's btlseqTurn).
     */
    void seqMain();
    void seqTurn();
    /** The start of a turn: the turn count goes up and the turn's rules are judged (name invented). */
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
    // The m_Kind of the operation chosen (mainOperationList).
    s32 m_OperationKind;  // 0x1d6c
    // The UNITKIND_PARTY_* of the partner chosen in the partner change's list (mainChangePartyList).
    CommandUnitKind m_ChangePartyKind;  // 0x1d70
    // The m_Kind of the multi-item entry chosen (mainMultiItemList).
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
    // Set while the open menu takes input: the ring or the list is in place (UIRingCommand, UICommandList).
    bool m_InputReady;  // 0x1d9c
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
    s32 reserved_1df4;   // 0x1df4
    s32 reserved_1df8;   // 0x1df8
    s32 m_LvupConfirmCursor; // 0x1dfc
    s32 m_LvupConfirmSelect; // 0x1e00
    s32 m_LvupConfirmNum; // 0x1e04
    u32 m_LvupDispFlags;  // 0x1e08
    u8 pad_1e0c[0x1e10 - 0x1e0c];
    as::ContextHandle m_LvupEventContext;  // 0x1e10
    u8 pad_1e28[0x1e30 - 0x1e28];
    /** One of the three stat objects of the level-up selection (HP, FP, BP). */
    struct LvupObject {
        math::Vec3 m_Pos;    // 0x00
        math::Vec3 m_Scale;  // 0x10
        u64 reserved_20 = 0;        // 0x20
        u64 reserved_28 = 0;        // 0x28
        u64 reserved_30;        // 0x30
        s32 m_ParamDisp;     // 0x38: the object shows its level-up value
        s32 reserved_3c;        // 0x3c
        s32 reserved_40;        // 0x40
        bool reserved_44;   // 0x44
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
static_assert(offsetof(CommandWork::LvupObject, reserved_44) == 0x44, "CommandWork::LvupObject layout");

/** Whether the menus take input now: the menu's event started, or the ring stands still. */
// FAKE: not in the original, which inlines it (src/wld/btl/sub.cpp).
__attribute__((visibility("hidden"))) bool BtlIsCommandInputReady();

}  // namespace btl
}  // namespace wld
