// The script namespace `btl::seq`: natives that follow the battle's sequence and its command
// menu (wld::btl::BattleWork, wld::btl::CommandWork).

#include <random>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "ui/hud/win_mario_rank.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/ui/ui.h"

using namespace wld::btl;

// Whether the battle is in phase `phase`.
static bool CheckPhase(s32 phase) {
    s32 now = g_BattleWork->m_Phase;
    as::Context::current()->done();
    return now == phase;
}

// Makes the next unit wait before it acts. Guess: from the name.
static void ForceWaitNextUnitAction() {
    g_BattleWork->m_BattleFlags |= 0x2000;
    as::Context::current()->done();
}

// Whether the player is choosing a target.
static bool IsPhaseSelectTarget() {
    u32 flags = g_BattleWork->m_Command->m_Flags;
    as::Context::current()->done();
    return (flags & COMMAND_FLAG_SELECT_TARGET) != 0;
}

// Sets which of HP, FP and BP the cursor of the level-up screen is on.
static void _set_lvup_status_cursor(s32 cursor) {
    g_BattleWork->m_Command->m_LvupStatusCursor = cursor;
    as::Context::current()->done();
}

// Sets or clears display flags of the level-up screen.
static void _lvup_disp_flag_onoff(bool onoff, s32 flag) {
    CommandWork* command = g_BattleWork->m_Command;
    if (onoff) {
        command->m_LvupDispFlags |= flag;
    } else {
        command->m_LvupDispFlags &= ~flag;
    }
    as::Context::current()->done();
}

// Whether the player is at the command ring.
static bool IsSelectRingCommand() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return static_cast<u32>(state) < 6;
}

// Whether the player is choosing an attack or item.
static bool IsSelectWeapon() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 6 && state < 12;
}

// Whether the player is choosing the target of an attack or item.
static bool IsSelectWeaponTarget() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 12 && state < 14;
}

// Whether the player is choosing a tactic such as Appeal or running away.
static bool IsSelectOperation() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 22 && state < 28;
}

// Whether the player is choosing a partner to switch to.
static bool IsSelectChangeParty() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 28 && state < 31;
}

// Puts the cursor of Mario's command ring back on the first entry.
static void ResetMarioRingCommand() {
    g_BattleWork->m_Command->m_MarioActClass.m_Index = 0;
    as::Context::current()->done();
}

// Puts the cursor of the partner's command ring back on the first entry.
static void ResetPartyRingCommand() {
    g_BattleWork->m_Command->m_PartyActClass.m_Index = 0;
    as::Context::current()->done();
}

// The unit the player is choosing a command for.
static s32 GetSelectCommandUnit() {
    as::Context::current()->done();
    return g_BattleWork->m_AttackUnitId;
}

// How many partners the list of partners shows.
static s32 GetSelectChangePartyNum() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_ChangePartyCursor.m_Num;
}

// Which entry of the list of partners the cursor is on.
static s32 GetSelectChangePartyIndex() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_ChangePartyCursor.m_Index;
}

// Whether the partner under the cursor can be chosen.
static bool GetSelectChangePartyEnable() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_ChangeParty[command->m_ChangePartyCursor.m_Index].m_Enable;
}

// The kind of command the cursor of the command ring is on.
static s32 GetSelectRingCommand() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* actClass = kind == unit::KIND_ID_MARIO ? &command->m_MarioActClass : &command->m_PartyActClass;
    return command->m_Ring[actClass->m_Index].m_Kind;
}

// Puts the cursor of Mario's command ring on the command of kind `kind`, if it is there.
static void SetMarioRingCommand(s32 kind) {
    CommandWork* command = g_BattleWork->m_Command;
    for (s32 i = 0; i < command->m_MarioActClass.m_Num; i++) {
        if (command->m_Ring[i].m_Kind == kind) {
            command->m_MarioActClass.m_Index = i;
            break;
        }
    }
    as::Context::current()->done();
}

// Puts the cursor of the partner's command ring on the command of kind `kind`, if it is there.
static void SetPartyRingCommand(s32 kind) {
    CommandWork* command = g_BattleWork->m_Command;
    for (s32 i = 0; i < command->m_PartyActClass.m_Num; i++) {
        if (command->m_Ring[i].m_Kind == kind) {
            command->m_PartyActClass.m_Index = i;
            break;
        }
    }
    as::Context::current()->done();
}

// How many entries the list of tactics has.
static s32 GetSelectOperationNum() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return operation->m_Num;
}

// Which entry of the list of tactics the cursor is on.
static s32 GetSelectOperationIndex() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return operation->m_Index;
}

// The kind of tactic the cursor is on.
static s32 GetSelectOperationKind() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return command->m_Operations[operation->m_Index].m_Kind;
}

// Whether the tactic under the cursor can be chosen.
static bool GetSelectOperationEnable() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return command->m_Operations[operation->m_Index].m_Enable;
}

// The cursor of menu `kind` (CommandWork::m_ActKind) for the attacking unit, or null (as in
// src/script/btl/command.cpp).
static inline CommandCursor* GetActCursor(CommandWork* command, s32 kind) {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    switch (kind) {
    case seq::ACTCLASS_JUMP:
        return &command->m_JumpCursor;
    case seq::ACTCLASS_HAMMER:
        return &command->m_HammerCursor;
    case seq::ACTCLASS_ITEM:
        return &command->m_ItemCursor;
    case seq::ACTCLASS_MULTI_ITEM:
        return &command->m_MultiItemCursor;
    case seq::ACTCLASS_SUPER_ACTION:
        return &command->m_SuperActionCursor;
    case seq::ACTCLASS_OPERATION:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioOperation;
        }
        return &command->m_PartyOperation;
    case seq::ACTCLASS_PARTY_TECH:
        return &command->m_PartyTechCursor;
    case seq::ACTCLASS_CHANGE_PARTY:
        return &command->m_ChangePartyCursor;
    case ACTKIND_SELECT_ACT_CLASS:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioActClass;
        }
        return &command->m_PartyActClass;
    case ACTKIND_SPECIAL:
        return &command->m_SpecialCursor;
    }
    return nullptr;
}

// Ends a native that waits: done once `end`, called again otherwise.
static inline void DoneOrWait(bool end) {
    as::Context* context = as::Context::current();
    if (end) {
        context->done();
    } else {
        context->wait();
    }
}

// Does nothing in this version.
// 0x71007adb40
static void GoNextUnitAction(s32 id) {
    // The unit's index is worked out and not used.
    BattleTransID(as::Context::current(), id);
    as::Context::current()->done();
}

// Whether the battle is decided.
// 0x71007add10
static bool CheckConcluded() {
    bool concluded = g_BattleWork->m_Command->checkConcluded(false);
    as::Context::current()->done();
    return concluded;
}

// Closes the picture that opens the level-up screen and waits until it has closed.
// 0x71007adea0
static void _fade_entry_close() {
    if (as::Context::running()->isFirstCall()) {
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>()->startEntryClose();
    }
    bool end = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>()->isEntryCloseEnd();
    DoneOrWait(end);
}

// Starts the audience's celebration of a level-up.
// 0x71007adfe0
static void _lvup_ap_recover_full() {
    g_BattleWork->m_Audience->m_LevelUpFever = true;
    as::Context::current()->done();
}

// Hides the enemies for the level-up screen.
// 0x71007ae0b0
static void _disable_enemy_unit_disp() {
    DisableEnemyUnitDisp();
    as::Context::current()->done();
}

// Does nothing visible in this version: it only looks up the level-up screen.
// 0x71007ae170
static void _lvup_select_object_init() {
    // The level-up screen is only looked up.
    g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>();
    as::Context::current()->done();
}

// Opens the picture that starts the level-up screen and waits until it is open.
// 0x71007ae240
static void _fade_entry_open() {
    if (as::Context::running()->isFirstCall()) {
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>()->startEntryOpen();
    }
    bool end = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>()->isEntryOpenEnd();
    DoneOrWait(end);
}

// Shows the new values on the three choices of the level-up screen.
// 0x71007ae450
static void _lvup_select_obj_lvup_param_disp() {
    CommandWork* command = g_BattleWork->m_Command;
    command->m_LvupObjects[0].m_ParamDisp = 1;
    command->m_LvupObjects[1].m_ParamDisp = 1;
    command->m_LvupObjects[2].m_ParamDisp = 1;
    as::Context::current()->done();
}

// Moves the choice between HP, FP and BP on the level-up screen and waits until the move is done.
// 0x71007ae600
static void _lvup_object_select_move() {
    if (as::Context::running()->isFirstCall()) {
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>()->startSelectMove();
    }
    wld::btl::ui::UILevelUp* lvup = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UILevelUp>();
    // Waits while the cursor is off the objects or the selected object is still moving.
    bool wait = true;
    if (lvup->m_SelectIndex != 3) {
        wait = lvup->m_SelectObjects[lvup->m_SelectIndex].m_State == 3;
    }
    as::Context* context = as::Context::current();
    if (wait) {
        context->wait();
    } else {
        context->done();
    }
}

// Plays the bounce of the chosen object of the level-up screen.
// 0x71007ae770
static void _lvup_object_decide_bound() {
    // The first-call flag is read and not used.
    as::Context::running()->isFirstCall();
    wld::btl::ui::PlayLevelUpObjectBound();
    as::Context::current()->done();
}

// The message for the rank Mario gets at his present level.
// 0x71007ae8c0
static as::string _get_rank_up_msg() {
    // The entry is re-addressed from its index each step (an index and a pointer stepping
    // together keep the loop rotated, with the first entry tested before it).
    s32 i = 0;
    const ::ui::hud::WinMarioRank* rank = ::ui::hud::g_WinMarioRanks;
    while (rank->level != pouch::g_PouchData->level) {
        rank = &::ui::hud::g_WinMarioRanks[++i];
    }
    const char* msg = rank->rankUpMsg;
    as::Context::current()->done();
    return as::string(msg);
}

// The shell that guards the unit (Koops's Shell Shield), or -1 when there is none.
// 0x71007ae9b0
static s32 _check_guard_koura(s32 id) {
    s32 index = BattleTransID(as::Context::current(), id);
    unit::BTLUNIT* unit = g_BattleWork->m_Units[(u32)index];
    s32 koura = -1;
    unit::BTLUNIT* guard;
    if ((unit->m_Attribute & unit::UNITATTR_KouraGuard) && (guard = unit->getGuardKoura()) != nullptr) {
        koura = guard->m_Id;
    }
    as::Context::current()->done();
    return koura;
}

// Gives every unit with the lucky start badge one of its good effects at random.
// 0x71007af4d0
static void _set_effect_luck() {
    // The lucky weapon takes one of the status effects of the base weapon at random.
    data::WEAPON* base = data::g_WeaponTable.Find("OTHER_WEAPON_NANIKA_LUCKY_BASE");
    data::WEAPON* lucky = data::g_WeaponTable.Find("OTHER_WEAPON_NANIKA_LUCKY");
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || unit->m_BadgeNanikaLucky == 0) {
            continue;
        }
        // The picked effect's two values are copied from `base`, and the other three effects of
        // `lucky` are cleared (the last two of them through one 16-byte clear).
        // Field addresses that several cases share are taken next to getStatus, before the dead
        // check (a block of its own, so they are not sunk into the case that uses them), and the
        // pointers are declared last-used first: main's hoisted address order and phi order.
        s32* clearPair;
        s32* clearSecond;
        s32* clearFirst;
        s32* toSecond;
        s32* fromSecond;
        s32* toFirst;
        s32* fromFirst;
        s32* luckyHpTurn;
        s32* baseHpTurn;
        s32* baseHpStrength;
        s32* luckyHpStrength;
        s32* luckyBiriRate;
        s32* luckyBiriTurn;
        s32* luckyYokeRate;
        s32* luckyYokeTurn;
        {
            s32 turn;
            s32 power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            luckyHpTurn = &lucky->m_RegenerationHpTurn;
            baseHpTurn = &base->m_RegenerationHpTurn;
            baseHpStrength = &base->m_RegenerationHpStrength;
            luckyHpStrength = &lucky->m_RegenerationHpStrength;
            luckyBiriRate = &lucky->m_BiribiriRate;
            luckyBiriTurn = &lucky->m_BiribiriTurn;
            luckyYokeRate = &lucky->m_YokeyokeRate;
            luckyYokeTurn = &lucky->m_YokeyokeTurn;
            if (turn != 0) {
                continue;
            }
        }
        switch (math::Randi(3)) {
        case 0:
            fromFirst = &base->m_BiribiriRate;
            fromSecond = &base->m_BiribiriTurn;
            toFirst = luckyBiriRate;
            toSecond = luckyBiriTurn;
            clearFirst = luckyYokeRate;
            clearSecond = luckyYokeTurn;
            clearPair = luckyHpTurn;
            break;
        case 1:
            fromFirst = &base->m_YokeyokeRate;
            fromSecond = &base->m_YokeyokeTurn;
            toFirst = luckyYokeRate;
            toSecond = luckyYokeTurn;
            clearFirst = luckyBiriRate;
            clearSecond = luckyBiriTurn;
            clearPair = luckyHpTurn;
            break;
        case 2:
            fromFirst = baseHpTurn;
            fromSecond = baseHpStrength;
            toFirst = luckyHpTurn;
            toSecond = luckyHpStrength;
            clearFirst = &lucky->m_RegenerationFpTurn;
            clearSecond = &lucky->m_RegenerationFpStrength;
            clearPair = luckyBiriRate;
            break;
        default:
            fromFirst = &base->m_RegenerationFpTurn;
            fromSecond = &base->m_RegenerationFpStrength;
            toFirst = &lucky->m_RegenerationFpTurn;
            toSecond = &lucky->m_RegenerationFpStrength;
            clearFirst = luckyHpTurn;
            clearSecond = luckyHpStrength;
            clearPair = luckyBiriRate;
            break;
        }
        *toFirst = *fromFirst;
        *toSecond = *fromSecond;
        *clearFirst = 0;
        *clearSecond = 0;
        memset(clearPair, 0, 4 * sizeof(s32));
        unit::UNITPARTS* parts = unit->findBodyParts();
        unit::BTLUNIT* system = nullptr;
        for (s32 j = 0; j < UNIT_MAX; j++) {
            unit::BTLUNIT* other = g_BattleWork->m_Units[j];
            if (other != nullptr && other->m_Kind == "UNITKIND_NPC_SYSTEM") {
                system = other;
                break;
            }
        }
        BattleSetStatusDamageFromWeapon(system, unit, parts, lucky, 0x100);
        math::Vec3 pos = unit->m_Position;
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>()->showSuccess(10, pos.get_x(), pos.get_y(), pos.get_z());
    }
    as::Context::current()->done();
}

// The messages of CommandWork::m_CmdError, from 1 (0x7100ee27b0).
// FAKE: used. Otherwise link-time optimisation turns the table into one of relative offsets; the
// game indexes absolute pointers.
__attribute__((used)) static const char* const s_CmdErrorMsgs[] = {
    "btl_msg_cmderror_no_fp",
    "btl_msg_cmderror_no_ap",
    "btl_msg_cmderror_no_select_now",
    "btl_msg_cmderror_no_jump_target",
    "btl_msg_cmderror_no_hammer_target",
    "btl_msg_cmderror_no_select_ex_monosiri",
};

// The message that says why the chosen command cannot be used.
// 0x71007aeed0
static as::string _get_msg() {
    u32 error = g_BattleWork->m_Command->m_CmdError - 1;
    const char* msg = "btl_msg_cmderror_no_select_now";
    if (error < 6) {
        s32 index = error;
        // FAKE: empty asm barrier; the game indexes with the sign-extended s32 (sxtw), which the
        // range test would otherwise let the optimiser turn into a zero extension.
        FAKE_VALUE(index);
        msg = s_CmdErrorMsgs[index];
    }
    as::Context::current()->done();
    return as::string(msg);
}

// Whether the battle is waiting for the player's command.
// 0x71007aefd0
static bool IsSeqCommand() {
    as::Context::current()->done();
    // The two act steps of the command input (0x6000001 and 0x6000002).
    return (u32)(g_BattleWork->m_SeqAct - 0x6000001) < 2;
}

// How many entries the list of attacks or items has; 0 when no list is open.
// 0x71007afa10
static s32 GetSelectWeaponNum() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = GetActCursor(command, command->m_ActKind);
    as::Context::current()->done();
    return cursor != nullptr ? cursor->m_Num : 0;
}

// Which entry of the list of attacks or items the cursor is on; -1 when no list is open.
// 0x71007afba0
static s32 GetSelectWeaponIndex() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = GetActCursor(command, command->m_ActKind);
    as::Context::current()->done();
    return cursor != nullptr ? cursor->m_Index : -1;
}

// Whether the attack or item under the cursor can be chosen.
// 0x71007afd30
static bool GetSelectWeaponEnable() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = GetActCursor(command, command->m_ActKind);
    as::Context::current()->done();
    return cursor != nullptr ? command->m_Weapons[cursor->m_Index].m_Enable : false;
}

// Whether Mario and his partner can swap places now.
// 0x71007b0500
static bool CheckChangePositionEnable() {
    bool enable = g_BattleWork->m_Command->checkChangePositionEnable();
    as::Context::current()->done();
    return enable;
}

// Makes it the enemies' turn to attack.
// 0x71007b05d0
static void ChangeSeqAttackEnemy() {
    g_BattleWork->m_Phase = 0x4000003;
    g_BattleWork->m_SeqMove = 0x5000000;
    as::Context::current()->done();
}

// Makes it the player's turn to attack.
// 0x71007b06a0
static void ChangeSeqAttackPlayer() {
    g_BattleWork->m_Phase = 0x4000001;
    g_BattleWork->m_SeqMove = 0x5000000;
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::seq");
static as::RegisterGlobalProperty s_UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE("btl::seq", "as_s32 UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE", &wld::btl::seq::UNITMOVEPHASE_MAPOBJ_PLAYER_BEFORE);
static as::RegisterGlobalProperty s_UNITMOVEPHASE_PLAYER("btl::seq", "as_s32 UNITMOVEPHASE_PLAYER", &wld::btl::seq::UNITMOVEPHASE_PLAYER);
static as::RegisterGlobalProperty s_UNITMOVEPHASE_MAPOBJ_MONSTER_BEFORE("btl::seq", "as_s32 UNITMOVEPHASE_MAPOBJ_MONSTER_BEFORE", &wld::btl::seq::UNITMOVEPHASE_MAPOBJ_MONSTER_BEFORE);
static as::RegisterGlobalProperty s_UNITMOVEPHASE_MONSTER("btl::seq", "as_s32 UNITMOVEPHASE_MONSTER", &wld::btl::seq::UNITMOVEPHASE_MONSTER);
static as::RegisterGlobalProperty s_UNITMOVEPHASE_MAPOBJ("btl::seq", "as_s32 UNITMOVEPHASE_MAPOBJ", &wld::btl::seq::UNITMOVEPHASE_MAPOBJ);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_INIT("btl::seq", "const as_s32 BTLSEQ_PHASE_INIT", &wld::btl::seq::BTLSEQ_PHASE_INIT);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE("btl::seq", "const as_s32 BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE", &wld::btl::seq::BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_PLAYER("btl::seq", "const as_s32 BTLSEQ_PHASE_PLAYER", &wld::btl::seq::BTLSEQ_PHASE_PLAYER);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE("btl::seq", "const as_s32 BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE", &wld::btl::seq::BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_MONSTER("btl::seq", "const as_s32 BTLSEQ_PHASE_MONSTER", &wld::btl::seq::BTLSEQ_PHASE_MONSTER);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_MAPOBJ("btl::seq", "const as_s32 BTLSEQ_PHASE_MAPOBJ", &wld::btl::seq::BTLSEQ_PHASE_MAPOBJ);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_END("btl::seq", "const as_s32 BTLSEQ_PHASE_END", &wld::btl::seq::BTLSEQ_PHASE_END);
static as::RegisterGlobalProperty s_BTLSEQ_PHASE_MONSTER_AFTER("btl::seq", "as_s32 BTLSEQ_PHASE_MONSTER_AFTER", &wld::btl::seq::BTLSEQ_PHASE_MONSTER_AFTER);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_GETEXP("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_GETEXP", &wld::btl::seq::BTLSEQEND_DISPFLAG_GETEXP);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_GETEXPCOUNT("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_GETEXPCOUNT", &wld::btl::seq::BTLSEQEND_DISPFLAG_GETEXPCOUNT);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_MARIOEXP("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_MARIOEXP", &wld::btl::seq::BTLSEQEND_DISPFLAG_MARIOEXP);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_LVUP_SELECT("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_LVUP_SELECT", &wld::btl::seq::BTLSEQEND_DISPFLAG_LVUP_SELECT);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_LVUP_CONFIRM("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_LVUP_CONFIRM", &wld::btl::seq::BTLSEQEND_DISPFLAG_LVUP_CONFIRM);
static as::RegisterGlobalProperty s_BTLSEQEND_DISPFLAG_LVUP_HELP("btl::seq", "as_s32 BTLSEQEND_DISPFLAG_LVUP_HELP", &wld::btl::seq::BTLSEQEND_DISPFLAG_LVUP_HELP);
static as::RegisterGlobalProperty s_ACTCLASS_JUMP("btl::seq", "const as_s32 ACTCLASS_JUMP", &wld::btl::seq::ACTCLASS_JUMP);
static as::RegisterGlobalProperty s_ACTCLASS_HAMMER("btl::seq", "const as_s32 ACTCLASS_HAMMER", &wld::btl::seq::ACTCLASS_HAMMER);
static as::RegisterGlobalProperty s_ACTCLASS_ITEM("btl::seq", "const as_s32 ACTCLASS_ITEM", &wld::btl::seq::ACTCLASS_ITEM);
static as::RegisterGlobalProperty s_ACTCLASS_MULTI_ITEM("btl::seq", "const as_s32 ACTCLASS_MULTI_ITEM", &wld::btl::seq::ACTCLASS_MULTI_ITEM);
static as::RegisterGlobalProperty s_ACTCLASS_SUPER_ACTION("btl::seq", "const as_s32 ACTCLASS_SUPER_ACTION", &wld::btl::seq::ACTCLASS_SUPER_ACTION);
static as::RegisterGlobalProperty s_ACTCLASS_OPERATION("btl::seq", "const as_s32 ACTCLASS_OPERATION", &wld::btl::seq::ACTCLASS_OPERATION);
static as::RegisterGlobalProperty s_ACTCLASS_PARTY_TECH("btl::seq", "const as_s32 ACTCLASS_PARTY_TECH", &wld::btl::seq::ACTCLASS_PARTY_TECH);
static as::RegisterGlobalProperty s_ACTCLASS_CHANGE_POSITION("btl::seq", "const as_s32 ACTCLASS_CHANGE_POSITION", &wld::btl::seq::ACTCLASS_CHANGE_POSITION);
static as::RegisterGlobalProperty s_ACTCLASS_CHANGE_PARTY("btl::seq", "const as_s32 ACTCLASS_CHANGE_PARTY", &wld::btl::seq::ACTCLASS_CHANGE_PARTY);
static as::RegisterGlobalProperty s_ACTCLASS_LECTURE_END("btl::seq", "const as_s32 ACTCLASS_LECTURE_END", &wld::btl::seq::ACTCLASS_LECTURE_END);
static as::RegisterGlobalProperty s_ACTCLASS_GUARD("btl::seq", "const as_s32 ACTCLASS_GUARD", &wld::btl::seq::ACTCLASS_GUARD);
static as::RegisterGlobalProperty s_ACTCLASS_SUPER_GUARD("btl::seq", "const as_s32 ACTCLASS_SUPER_GUARD", &wld::btl::seq::ACTCLASS_SUPER_GUARD);
static as::RegisterGlobalProperty s_ACT_OPERATION_DEFEND("btl::seq", "const as_s32 ACT_OPERATION_DEFEND", &wld::btl::seq::ACT_OPERATION_DEFEND);
static as::RegisterGlobalProperty s_ACT_OPERATION_APPEAL("btl::seq", "const as_s32 ACT_OPERATION_APPEAL", &wld::btl::seq::ACT_OPERATION_APPEAL);
static as::RegisterGlobalProperty s_ACT_OPERATION_NO_ACT("btl::seq", "const as_s32 ACT_OPERATION_NO_ACT", &wld::btl::seq::ACT_OPERATION_NO_ACT);
static as::RegisterGlobalProperty s_ACT_OPERATION_ESCAPE("btl::seq", "const as_s32 ACT_OPERATION_ESCAPE", &wld::btl::seq::ACT_OPERATION_ESCAPE);
static as::RegisterGlobalProperty s_ACT_OPERATION_CHARGE("btl::seq", "const as_s32 ACT_OPERATION_CHARGE", &wld::btl::seq::ACT_OPERATION_CHARGE);
static as::RegisterGlobalProperty s_ACT_OPERATION_SUPER_CHARGE("btl::seq", "const as_s32 ACT_OPERATION_SUPER_CHARGE", &wld::btl::seq::ACT_OPERATION_SUPER_CHARGE);
static as::RegisterGlobalProperty s_ACT_OPERATION_WAKEUP("btl::seq", "const as_s32 ACT_OPERATION_WAKEUP", &wld::btl::seq::ACT_OPERATION_WAKEUP);
static as::RegisterGlobalProperty s_ACT_OPERATION_CHANGE("btl::seq", "const as_s32 ACT_OPERATION_CHANGE", &wld::btl::seq::ACT_OPERATION_CHANGE);
static as::RegisterGlobalFunction s_CheckPhase("btl::seq", asFUNCTION(CheckPhase), "bool CheckPhase(as_s32 phase)");
static as::RegisterGlobalFunction s_GoNextUnitAction("btl::seq", asFUNCTION(GoNextUnitAction), "void GoNextUnitAction(as_s32 id)");
static as::RegisterGlobalFunction s_ForceWaitNextUnitAction("btl::seq", asFUNCTION(ForceWaitNextUnitAction), "void ForceWaitNextUnitAction()");
static as::RegisterGlobalFunction s_CheckConcluded("btl::seq", asFUNCTION(CheckConcluded), "bool CheckConcluded()");
static as::RegisterGlobalFunction s_IsPhaseSelectTarget("btl::seq", asFUNCTION(IsPhaseSelectTarget), "bool IsPhaseSelectTarget()");
static as::RegisterGlobalFunction s__fade_entry_close("btl::seq", asFUNCTION(_fade_entry_close), "void _fade_entry_close()");
static as::RegisterGlobalFunction s__lvup_ap_recover_full("btl::seq", asFUNCTION(_lvup_ap_recover_full), "void _lvup_ap_recover_full()");
static as::RegisterGlobalFunction s__disable_enemy_unit_disp("btl::seq", asFUNCTION(_disable_enemy_unit_disp), "void _disable_enemy_unit_disp()");
static as::RegisterGlobalFunction s__lvup_select_object_init("btl::seq", asFUNCTION(_lvup_select_object_init), "void _lvup_select_object_init()");
static as::RegisterGlobalFunction s__fade_entry_open("btl::seq", asFUNCTION(_fade_entry_open), "void _fade_entry_open()");
static as::RegisterGlobalFunction s__set_lvup_status_cursor("btl::seq", asFUNCTION(_set_lvup_status_cursor), "void _set_lvup_status_cursor(as_s32 cursor)");
static as::RegisterGlobalFunction s__lvup_select_obj_lvup_param_disp("btl::seq", asFUNCTION(_lvup_select_obj_lvup_param_disp), "void _lvup_select_obj_lvup_param_disp()");
static as::RegisterGlobalFunction s__lvup_disp_flag_onoff("btl::seq", asFUNCTION(_lvup_disp_flag_onoff), "void _lvup_disp_flag_onoff(bool onoff, as_s32 flag)");
static as::RegisterGlobalFunction s__lvup_object_select_move("btl::seq", asFUNCTION(_lvup_object_select_move), "void _lvup_object_select_move()");
static as::RegisterGlobalFunction s__lvup_object_decide_bound("btl::seq", asFUNCTION(_lvup_object_decide_bound), "void _lvup_object_decide_bound()");
static as::RegisterGlobalFunction s__get_rank_up_msg("btl::seq", asFUNCTION(_get_rank_up_msg), "string _get_rank_up_msg()");
static as::RegisterGlobalFunction s__check_guard_koura("btl::seq", asFUNCTION(_check_guard_koura), "as_s32 _check_guard_koura(as_s32 id)");
static as::RegisterGlobalFunction s__set_effect_luck("btl::seq", asFUNCTION(_set_effect_luck), "void _set_effect_luck()");
static as::RegisterGlobalFunction s__get_msg("btl::seq", asFUNCTION(_get_msg), "string _get_msg()");
static as::RegisterGlobalFunction s_IsSeqCommand("btl::seq", asFUNCTION(IsSeqCommand), "bool IsSeqCommand()");
static as::RegisterGlobalFunction s_IsSelectRingCommand("btl::seq", asFUNCTION(IsSelectRingCommand), "bool IsSelectRingCommand()");
static as::RegisterGlobalFunction s_IsSelectWeapon("btl::seq", asFUNCTION(IsSelectWeapon), "bool IsSelectWeapon()");
static as::RegisterGlobalFunction s_IsSelectWeaponTarget("btl::seq", asFUNCTION(IsSelectWeaponTarget), "bool IsSelectWeaponTarget()");
static as::RegisterGlobalFunction s_IsSelectOperation("btl::seq", asFUNCTION(IsSelectOperation), "bool IsSelectOperation()");
static as::RegisterGlobalFunction s_IsSelectChangeParty("btl::seq", asFUNCTION(IsSelectChangeParty), "bool IsSelectChangeParty()");
static as::RegisterGlobalFunction s_GetSelectRingCommand("btl::seq", asFUNCTION(GetSelectRingCommand), "as_s32 GetSelectRingCommand()");
static as::RegisterGlobalFunction s_SetMarioRingCommand("btl::seq", asFUNCTION(SetMarioRingCommand), "void SetMarioRingCommand(as_s32 cmd)");
static as::RegisterGlobalFunction s_SetPartyRingCommand("btl::seq", asFUNCTION(SetPartyRingCommand), "void SetPartyRingCommand(as_s32 cmd)");
static as::RegisterGlobalFunction s_ResetMarioRingCommand("btl::seq", asFUNCTION(ResetMarioRingCommand), "void ResetMarioRingCommand()");
static as::RegisterGlobalFunction s_ResetPartyRingCommand("btl::seq", asFUNCTION(ResetPartyRingCommand), "void ResetPartyRingCommand()");
static as::RegisterGlobalFunction s_GetSelectCommandUnit("btl::seq", asFUNCTION(GetSelectCommandUnit), "as_s32 GetSelectCommandUnit()");
static as::RegisterGlobalFunction s_GetSelectWeaponNum("btl::seq", asFUNCTION(GetSelectWeaponNum), "as_s32 GetSelectWeaponNum()");
static as::RegisterGlobalFunction s_GetSelectWeaponIndex("btl::seq", asFUNCTION(GetSelectWeaponIndex), "as_s32 GetSelectWeaponIndex()");
static as::RegisterGlobalFunction s_GetSelectWeaponEnable("btl::seq", asFUNCTION(GetSelectWeaponEnable), "bool GetSelectWeaponEnable()");
static as::RegisterGlobalFunction s_GetSelectOperationNum("btl::seq", asFUNCTION(GetSelectOperationNum), "as_s32 GetSelectOperationNum()");
static as::RegisterGlobalFunction s_GetSelectOperationIndex("btl::seq", asFUNCTION(GetSelectOperationIndex), "as_s32 GetSelectOperationIndex()");
static as::RegisterGlobalFunction s_GetSelectOperationKind("btl::seq", asFUNCTION(GetSelectOperationKind), "as_s32 GetSelectOperationKind()");
static as::RegisterGlobalFunction s_GetSelectOperationEnable("btl::seq", asFUNCTION(GetSelectOperationEnable), "bool GetSelectOperationEnable()");
static as::RegisterGlobalFunction s_GetSelectChangePartyNum("btl::seq", asFUNCTION(GetSelectChangePartyNum), "as_s32 GetSelectChangePartyNum()");
static as::RegisterGlobalFunction s_GetSelectChangePartyIndex("btl::seq", asFUNCTION(GetSelectChangePartyIndex), "as_s32 GetSelectChangePartyIndex()");
static as::RegisterGlobalFunction s_GetSelectChangePartyEnable("btl::seq", asFUNCTION(GetSelectChangePartyEnable), "bool GetSelectChangePartyEnable()");
static as::RegisterGlobalFunction s_CheckChangePositionEnable("btl::seq", asFUNCTION(CheckChangePositionEnable), "bool CheckChangePositionEnable()");
static as::RegisterGlobalFunction s_ChangeSeqAttackEnemy("btl::seq", asFUNCTION(ChangeSeqAttackEnemy), "void ChangeSeqAttackEnemy()");
static as::RegisterGlobalFunction s_ChangeSeqAttackPlayer("btl::seq", asFUNCTION(ChangeSeqAttackPlayer), "void ChangeSeqAttackPlayer()");
