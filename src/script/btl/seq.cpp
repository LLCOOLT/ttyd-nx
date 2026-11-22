// The script namespace `btl::seq`: natives that follow the battle's sequence and its command
// menu (wld::btl::BattleWork, wld::btl::CommandWork).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/seq/constants.h"

using namespace wld::btl;

static bool CheckPhase(s32 phase) {
    s32 now = g_BattleWork->m_Phase;
    as::Context::current()->done();
    return now == phase;
}

static void ForceWaitNextUnitAction() {
    g_BattleWork->m_BattleFlags |= 0x2000;
    as::Context::current()->done();
}

static bool IsPhaseSelectTarget() {
    u32 flags = g_BattleWork->m_Command->m_Flags;
    as::Context::current()->done();
    return (flags & COMMAND_FLAG_SELECT_TARGET) != 0;
}

static void _set_lvup_status_cursor(s32 cursor) {
    g_BattleWork->m_Command->m_LvupStatusCursor = cursor;
    as::Context::current()->done();
}

static void _lvup_disp_flag_onoff(bool onoff, s32 flag) {
    CommandWork* command = g_BattleWork->m_Command;
    if (onoff) {
        command->m_LvupDispFlags |= flag;
    } else {
        command->m_LvupDispFlags &= ~flag;
    }
    as::Context::current()->done();
}

static bool IsSelectRingCommand() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return static_cast<u32>(state) < 6;
}

static bool IsSelectWeapon() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 6 && state < 12;
}

static bool IsSelectWeaponTarget() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 12 && state < 14;
}

static bool IsSelectOperation() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 22 && state < 28;
}

static bool IsSelectChangeParty() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    s32 state = command->m_State;
    return state >= 28 && state < 31;
}

static void ResetMarioRingCommand() {
    g_BattleWork->m_Command->m_MarioActClass.m_Index = 0;
    as::Context::current()->done();
}

static void ResetPartyRingCommand() {
    g_BattleWork->m_Command->m_PartyActClass.m_Index = 0;
    as::Context::current()->done();
}

static s32 GetSelectCommandUnit() {
    as::Context::current()->done();
    return g_BattleWork->m_AttackUnitId;
}

static s32 GetSelectChangePartyNum() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_SelectChangePartyNum;
}

static s32 GetSelectChangePartyIndex() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_SelectChangePartyIndex;
}

static bool GetSelectChangePartyEnable() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_ChangeParty[command->m_SelectChangePartyIndex].m_Enable;
}

static s32 GetSelectRingCommand() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* actClass = kind == unit::KIND_ID_MARIO ? &command->m_MarioActClass : &command->m_PartyActClass;
    return command->m_Ring[actClass->m_Index].m_Kind;
}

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

static s32 GetSelectOperationNum() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return operation->m_Num;
}

static s32 GetSelectOperationIndex() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return operation->m_Index;
}

static s32 GetSelectOperationKind() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return command->m_Operations[operation->m_Index].m_Kind;
}

static bool GetSelectOperationEnable() {
    BattleWork* work = g_BattleWork;
    CommandWork* command = work->m_Command;
    s32 kind = work->m_Units[(u32)work->m_AttackUnitId]->m_KindId;
    as::Context::current()->done();
    CommandCursor* operation = kind == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    return command->m_Operations[operation->m_Index].m_Enable;
}

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void GoNextUnitAction(s32);
__attribute__((visibility("hidden"))) bool CheckConcluded();
__attribute__((visibility("hidden"))) void _fade_entry_close();
__attribute__((visibility("hidden"))) void _lvup_ap_recover_full();
__attribute__((visibility("hidden"))) void _disable_enemy_unit_disp();
__attribute__((visibility("hidden"))) void _lvup_select_object_init();
__attribute__((visibility("hidden"))) void _fade_entry_open();
__attribute__((visibility("hidden"))) void _lvup_select_obj_lvup_param_disp();
__attribute__((visibility("hidden"))) void _lvup_object_select_move();
__attribute__((visibility("hidden"))) void _lvup_object_decide_bound();
__attribute__((visibility("hidden"))) as::string _get_rank_up_msg();
__attribute__((visibility("hidden"))) s32 _check_guard_koura(s32);
__attribute__((visibility("hidden"))) void _set_effect_luck();
__attribute__((visibility("hidden"))) as::string _get_msg();
__attribute__((visibility("hidden"))) bool IsSeqCommand();
__attribute__((visibility("hidden"))) s32 GetSelectWeaponNum();
__attribute__((visibility("hidden"))) s32 GetSelectWeaponIndex();
__attribute__((visibility("hidden"))) bool GetSelectWeaponEnable();
__attribute__((visibility("hidden"))) bool CheckChangePositionEnable();
__attribute__((visibility("hidden"))) void ChangeSeqAttackEnemy();
__attribute__((visibility("hidden"))) void ChangeSeqAttackPlayer();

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
