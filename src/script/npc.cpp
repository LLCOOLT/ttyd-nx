// The script namespace `npc`: field NPCs and enemies (their setup records, state, actions,
// prowling and view).

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <list>
#include <new>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/script.h"
#include "as/string.h"
#include "fs/elf_file.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/rounded_nonuniform_spline.h"
#include "math/vector.h"
#include "sys/system.h"
#include "wld/chr/hit_part.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/dispos_data.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_model.h"
#include "wld/res/res_script.h"
#include "wld/res/res_texture.h"

using wld::fld::npc::DisposData;
using wld::fld::npc::DisposNpc;
using wld::fld::npc::EntryData;
using wld::fld::npc::Npc;
using wld::fld::npc::NpcHandle;

// Constants that the scripts read.
static const s32 ACTION_TALK = 1 << 0;
static const s32 ACTION_SEARCH = 1 << 1;
static const s32 ACTION_STAMP_TOLERANCE = 1 << 2;
static const s32 ACTION_HAMMER_TOLERANCE = 1 << 3;
static const s32 ACTION_MUTEKI_NO_HIT = 1 << 4;
static const s32 ACTION_STAR_TOLERANCE = 1 << 5;
static const s32 ACTION_MUTEKI_FORCE_NOTIFY = 1 << 6;
static const s32 PROWL_TYPE_AREA = 0;
static const s32 PROWL_TYPE_LINE = 1;
static const s32 PROWL_SHAPE_RECT = 0;
static const s32 PROWL_SHAPE_CIRCLE = 1;
static const s32 PROWL_ORDER_RETURN = 0;
static const s32 PROWL_ORDER_LOOP = 1;
static const s32 RETURN_POINT_INIT = 0;
static const s32 RETURN_POINT_WATCH = 1;
static const s32 ExitReason_None = 0;
static const s32 ExitReason_Battle = 1;
static const s32 ExitReason_ParentDead = 2;
static const s32 ExitReason_FirstAttack = 3;
static const s32 EventStateType_Stop = 2;
static const s32 EventStateType_Pause = 1;
static const s32 EventStateType_Through = 3;
static const s32 ActionType_Init = 0;
static const s32 ActionType_Main = 1;
static const s32 ActionType_Entry = 2;
static const s32 ActionType_Reaction = 3;
static const s32 ActionType_Find = 4;
static const s32 ActionType_Lost = 5;
static const s32 ActionType_Return = 6;
static const s32 ActionType_Escaped = 7;
static const s32 ActionType_BattleGuest = 8;
static const s32 ActionType_Exit = 9;
static const s32 ActionType_ExitByStar = 10;
static const s32 ActionType_ExitByFirstAttack = 11;
static const s32 ActionType_ExitByDashAttack = 12;
static const s32 ActionType_ExitByGimmick = 13;
static const s32 ActionType_Draw = 14;
static const s32 ActionType_Talk = 15;
static const s32 ActionType_Fall = 16;
static const s32 ActionType_Damage = 17;
static const s32 ActionType_Encount = 18;

/** What scripts run to make and destroy the setup record of an NPC. */
static void ConstructDisposData(DisposData* self) {
    new (self) DisposData();
}

static void DestructDisposData(DisposData* self) {
    self->~DisposData();
}

// The texts of the setup record as the scripts read and write them: `x.m_name` calls get_m_name, and
// `x.m_name = ...` calls set_m_name.
static as::string get_m_name(const DisposData* self) {
    return self->name;
}

static as::string get_m_npc_Id(const DisposData* self) {
    return self->npcId;
}

static as::string get_m_btlSetId(const DisposData* self) {
    return self->btlSetId;
}

static as::string get_m_func_INIT(const DisposData* self) {
    return self->funcInit;
}

static as::string get_m_func_ENTRY(const DisposData* self) {
    return self->funcEntry;
}

static as::string get_m_func_MAIN(const DisposData* self) {
    return self->funcMain;
}

static as::string get_m_func_TALK(const DisposData* self) {
    return self->funcTalk;
}

static as::string get_m_func_ACTION(const DisposData* self) {
    return self->funcAction;
}

static as::string get_m_func_EXIT(const DisposData* self) {
    return self->funcExit;
}

static as::string get_m_func_ESCAPE(const DisposData* self) {
    return self->funcEscape;
}

static void set_m_name(as::string& value, DisposData* self) {
    self->name = value;
}

static void set_m_npc_Id(as::string& value, DisposData* self) {
    self->npcId = value;
}

static void set_m_btlSetId(as::string& value, DisposData* self) {
    self->btlSetId = value;
}

static void set_m_func_INIT(as::string& value, DisposData* self) {
    self->funcInit = value;
}

static void set_m_func_ENTRY(as::string& value, DisposData* self) {
    self->funcEntry = value;
}

static void set_m_func_MAIN(as::string& value, DisposData* self) {
    self->funcMain = value;
}

static void set_m_func_TALK(as::string& value, DisposData* self) {
    self->funcTalk = value;
}

static void set_m_func_ACTION(as::string& value, DisposData* self) {
    self->funcAction = value;
}

static void set_m_func_EXIT(as::string& value, DisposData* self) {
    self->funcExit = value;
}

static void set_m_func_ESCAPE(as::string& value, DisposData* self) {
    self->funcEscape = value;
}

/** Shows an NPC. */
static void Show(NpcHandle handle) {
    as::Context::current()->done();
    handle->show();
}

/** Hides an NPC. */
static void Hide(NpcHandle handle) {
    as::Context::current()->done();
    handle->hide();
}

/** Marks an NPC as beaten, for good. */
static void SetDefeat(NpcHandle handle) {
    as::Context::current()->done();
    handle.get()->m_Dispos.setDefeat(true);
}

/** Whether an NPC is marked as beaten. */
static bool IsDefeated(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_Dispos.isDefeated();
}

/**
 * The script of the running context, for the action functions it names; empty when the script is gone or no
 * longer registered.
 */
static as::ScriptHandle CurrentScript() {
    as::Script* script = as::Context::current()->m_Script.get();
    if (script == nullptr || script->m_HandleIndex == as::HandlePtr::INVALID_INDEX ||
        as::g_HandleTable[script->m_HandleIndex].ptr != script) {
        script = nullptr;
    }
    return as::ScriptHandle(script);
}

/** Sets the script function an NPC runs when it is hit. */
static void SwitchAction(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Reaction].set("npc_action", func_name.c_str(), CurrentScript(), true, false,
                                                         nullptr);
}

/** Sets the script function an NPC runs when it sees Mario. */
static void SwitchFind(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Find].set("npc_find", func_name.c_str(),
                                                     CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when it loses sight of Mario. */
static void SwitchLost(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Lost].set("npc_lost", func_name.c_str(),
                                                     CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs on its way back. */
static void SwitchReturn(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Return].set("npc_return", func_name.c_str(),
                                                       CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs after Mario fled from its battle. */
static void SwitchEscaped(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Escaped].set("npc_escaped", func_name.c_str(),
                                                        CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when a battle starts. */
static void SwitchEncount(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Encount].set("npc_encount", func_name.c_str(),
                                                        CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when it is beaten. */
static void SwitchExit(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_Exit].set("npc_exit", func_name.c_str(),
                                                     CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when the star beats it. */
static void SwitchExitByStar(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_ExitByStar].set("npc_exit_star", func_name.c_str(),
                                                           CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when a first strike beats it. */
static void SwitchExitByFirstAttack(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_ExitByFirstAttack].set("npc_exit_first_attack", func_name.c_str(),
                                                                  CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when a dash beats it. */
static void SwitchExitByDashAttack(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_ExitByDashAttack].set("npc_exit_dash_attack", func_name.c_str(),
                                                                 CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when something on the map beats it. */
static void SwitchExitByGimmick(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_ActionWork.m_Actions[ActionType_ExitByGimmick].set("npc_exit_gimmick", func_name.c_str(),
                                                              CurrentScript(), true, false, nullptr);
}

/** Sets the script function an NPC runs when Mario talks to it. */
static void SwitchTalk(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->setTalkEvent(func_name.c_str(), as::ScriptHandle(as::Context::current()->m_Script.get()));
}

/** Gives an NPC all its first script functions back. */
static void ResetSwitch(NpcHandle handle) {
    as::Context::current()->done();
    handle->resetSwitch();
}

/** Gives an NPC its first script function for `action_type` back. */
static void ResetSwitch(NpcHandle handle, s32 action_type) {
    as::Context::current()->done();
    handle->resetSwitch(action_type);
}

/** Sets all script functions of an NPC by their usual names. */
static void SwitchAll(NpcHandle handle) {
    as::Context::current()->done();
    handle->switchAll();
}

/** Sets all script functions of an NPC by their usual names, in the namespace `name_space`. */
static void SwitchAll(NpcHandle handle, const as::string& name_space) {
    as::Context::current()->done();
    handle.get()->switchAll(name_space.c_str());
}

/** Keeps an NPC in its state. */
static void LockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = true;
}

/** Lets an NPC change its state again. */
static void UnlockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = false;
}

/** Sets or clears the action flags `flg` of an NPC. */
static void SetActionFlag(NpcHandle handle, bool set, s32 flg) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_ActionFlags = !set ? npc->m_ActionFlags & ~flg : npc->m_ActionFlags | flg;
}

/** Whether an NPC has one of the action flags `flg`. */
static bool CheckActionFlag(NpcHandle handle, s32 flg) {
    as::Context::current()->done();
    return (handle->m_ActionFlags & flg) != 0;
}

/** The attack power of an NPC. */
static s32 GetAttackPower(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->attackPower;
}

/** Whether an NPC is an enemy. */
static bool IsEnemy(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemy;
}

/** Whether an NPC is an enemy that counts as an item. */
static bool IsEnemyItem(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemyItem;
}

/** Sets whether an NPC is an enemy that counts as an item. */
static void SetEnemyItem(NpcHandle handle, bool set) {
    handle->setEnemyItem(set);
    as::Context::current()->done();
}

/** Lets an NPC stay after it is beaten. */
static void Undead(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = true;
}

/** Ends Undead. */
static void UndeadOff(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = false;
}

/** Sets whether an NPC goes when Mario flees from its battle. */
static void SetDeleteOnEscaped(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnEscaped(is_delete);
}

/** Sets whether an NPC goes when it is beaten. */
static void SetDeleteOnDefeat(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnDefeat(is_delete);
}

/** Sets whether an NPC has a shape of its own for the hammer. */
static void SeparateHammerHit(NpcHandle handle, bool enable) {
    handle->setSeparateHammerHit(enable);
    as::Context::current()->done();
}

/** The size of an NPC's shape for the hammer. */
static math::Vec3 GetHammerHitSize(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitSize();
}

/** Sets the size of an NPC's shape for the hammer. */
static void SetHammerHitSize(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitSize(v);
    as::Context::current()->done();
}

/** Where an NPC's shape for the hammer is, from the NPC. */
static math::Vec3 GetHammerHitOffsetPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitOffsetPos();
}

/** Moves an NPC's shape for the hammer. */
static void SetHammerHitOffsetPos(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitOffsetPos(v);
    as::Context::current()->done();
}

/** Sets how an NPC's shape answers to the hammer. */
static void SetSwingHammerHit(NpcHandle handle, bool enable) {
    u32 reaction = static_cast<u32>(enable) - 1;
    wld::chr::FindPart(handle->m_HitShape, "hammerhit")->m_BlocksMask = reaction;
    as::Context::current()->done();
}

/** Lets an NPC be hit as something that flies. */
static void SetEnableCollision_Fly(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

/** Lets an NPC be hit as something that is thrown. */
static void SetEnableCollision_FlyWeapon(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

/** Keeps an NPC from seeing Mario. */
static void DisableFind(NpcHandle handle) {
    handle->m_FindDisabled = true;
    as::Context::current()->done();
}

/** Lets an NPC see Mario. */
static void EnableFind(NpcHandle handle) {
    handle->m_FindDisabled = false;
    as::Context::current()->done();
}

/** Keeps an NPC from seeing Mario for a while. */
static void PauseFind(NpcHandle handle) {
    handle->m_FindPaused = true;
    as::Context::current()->done();
}

/** Ends PauseFind. */
static void ResumePauseFind(NpcHandle handle) {
    handle->m_FindPaused = false;
    as::Context::current()->done();
}

/** Keeps an NPC from hearing Yoshi or the horn of a vehicle. */
static void DisableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = true;
    as::Context::current()->done();
}

/** Ends DisableVehicleHornFind. */
static void EnableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = false;
    as::Context::current()->done();
}

/** Keeps an NPC from starting a battle where it only comes near Mario. */
static void DisableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = true;
    as::Context::current()->done();
}

/** Ends DisableAreaEncount. */
static void EnableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = false;
    as::Context::current()->done();
}

/** Lets characters go through an NPC. */
static void DisableBlcok(NpcHandle handle) {
    handle->m_BlockDisabled = true;
    as::Context::current()->done();
}

/** Lets an NPC stand in the way. */
static void EnableBlock(NpcHandle handle) {
    handle->m_BlockDisabled = false;
    as::Context::current()->done();
}

/** Sets how an NPC walks about. */
static void SetProwlType(NpcHandle handle, s32 type) {
    handle->m_ProwlState.m_Type = type;
    as::Context::current()->done();
}

/** Keeps an NPC from walking about. */
static void DisableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = true;
    as::Context::current()->done();
}

/** Lets an NPC walk about. */
static void EnableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = false;
    as::Context::current()->done();
}

/** Lets an NPC float above the ground. */
static void EnableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = true;
}

/** Ends the floating of an NPC. */
static void DisableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = false;
}

/** Lets an NPC float if its kind does. */
static void InitFloating(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_Floating = npc->m_Data->floating;
}

/** Whether an NPC floats. */
static bool IsFloating(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Floating;
}

/** Sets how high above the ground an NPC is. */
static void SetFloorOffset(NpcHandle handle, f32 floor_offset) {
    as::Context::current()->done();
    handle->m_FloorOffset = floor_offset;
}

/** How high above the ground an NPC is. */
static f32 GetFloorOffset(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FloorOffset;
}

/** Keeps an NPC from turning to Mario as they talk. */
static void FixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = true;
    as::Context::current()->done();
}

/** Ends FixDirOnTalk. */
static void UnfixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = false;
    as::Context::current()->done();
}

/** Stops an NPC's main function while Mario can talk to it. */
static void PauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = true;
    as::Context::current()->done();
}

/** Ends PauseMainByTalkable. */
static void UnpauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = false;
    as::Context::current()->done();
}

/** Sets whether an NPC pays no attention to Mario in a talk. */
static void SetNoAttentionTalking(NpcHandle handle, bool no_attention) {
    handle->setNoAttentionTalking(no_attention);
    as::Context::current()->done();
}

/** Lets an NPC go back to its place. */
static void EnableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = true;
    as::Context::current()->done();
}

/** Keeps an NPC from going back to its place. */
static void DisableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = false;
    as::Context::current()->done();
}

/** Sends an NPC back to its place. */
static void ForceReturn(NpcHandle handle) {
    handle->m_ForceReturn = true;
    as::Context::current()->done();
}

/** Whether an NPC is on its way back after it saw Mario. */
static bool IsFoundReturn(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FoundReturn;
}

/** How fast an NPC walks. */
static f32 GetWalkMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_WalkMoveSpeed;
}

/** Sets how fast an NPC walks. */
static void SetWalkMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_WalkMoveSpeed = speed;
}

/** How fast an NPC chases Mario. */
static f32 GetChaseMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ChaseMoveSpeed;
}

/** Sets how fast an NPC chases Mario. */
static void SetChaseMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_ChaseMoveSpeed = speed;
}

/** Lets an NPC move at its walking speed. */
static void SetMoveSpeedToWalk(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_WalkMoveSpeed;
    as::Context::current()->done();
}

/** Lets an NPC move at its chasing speed. */
static void SetMoveSpeedToChase(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_ChaseMoveSpeed;
    as::Context::current()->done();
}

/** The same as SetChaseMoveSpeed. */
static void SetChaseSpeed(NpcHandle handle, f32 speed) {
    handle->m_ChaseMoveSpeed = speed;
    as::Context::current()->done();
}

/** Sets the chasing speed back to that of the NPC's kind. */
static void ResetChaseSpeed(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_ChaseMoveSpeed = npc->m_Data != nullptr ? npc->m_Data->chaseSpeed : -1.0f;
    as::Context::current()->done();
}

/** Turns an NPC to its first direction. */
static void RotToDispos(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_Dir = npc->m_FirstDir;
    as::Context::current()->done();
}

/** Whether an NPC still waits to come out. */
static bool IsPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isPreEntry();
}

/** Lets an NPC come out now. */
static void ForceRunPreEntry(NpcHandle handle) {
    handle->forceRunPreEntry();
    as::Context::current()->done();
}

/** Ends the waiting of an NPC without letting it come out. */
static void ClearPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    handle->clearPreEntry();
}

/** Lets an NPC wait before it comes out. */
static void SetPreEntry(NpcHandle handle) {
    handle->setPreEntry();
    as::Context::current()->done();
}

/** Where an NPC comes out. */
static const math::Vec3& GetPreEntryPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

/** The direction in which an NPC comes out. */
static f32 GetPreEntryDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

/** The first place of an NPC. */
static const math::Vec3& GetOriginalPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

/** Gives the first place of an NPC as a vector. */
static void GetOriginalPos(NpcHandle handle, math::Vec3& pos) {
    math::Vec3 first = handle->m_FirstPos;
    pos = first;
    as::Context::current()->done();
}

/** Gives the first place of an NPC as three numbers. */
static void GetOriginalPos(NpcHandle handle, f32& x, f32& y, f32& z) {
    math::Vec3 pos = handle->m_FirstPos;
    x = pos.get_x();
    y = pos.get_y();
    z = pos.get_z();
    as::Context::current()->done();
}

/** The x and z of an NPC's first place. */
static void GetOriginalPosXZ(NpcHandle handle, f32& x, f32& z) {
    math::Vec2 xz(handle->m_FirstPos);
    x = xz.x;
    z = xz.y;
    as::Context::current()->done();
}

/** Sets the first place of an NPC. */
static void SetOriginalPos(NpcHandle handle, const math::Vec3& pos) {
    math::Vec3 firstPos = pos;
    handle->m_FirstPos = firstPos;
    as::Context::current()->done();
}

/** The first direction of an NPC. */
static f32 GetOriginalDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

/** Sets the first direction of an NPC. */
static void SetOriginalDir(NpcHandle handle, f32 dir) {
    handle->m_FirstDir = dir;
    as::Context::current()->done();
}

/** Whether nothing stands between an NPC and Mario. */
static bool IsViewLine(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ViewLine;
}

/** How wide and how far an NPC sees. */
static void GetViewParam(NpcHandle handle, f32& angle, f32& dist) {
    Npc* npc = handle.operator->();
    f32 viewAngle = npc->m_View.angle;
    f32 viewDist = npc->m_View.dist;
    angle = viewAngle;
    dist = viewDist;
    as::Context::current()->done();
}

/** The area an NPC walks about in. */
static void GetProwlParam(NpcHandle handle, math::Vec3& center, math::Vec3& size, f32& rot) {
    Npc* npc = handle.operator->();
    const wld::fld::npc::NpcArea& area = npc->m_ProwlArea;
    math::Vec3 c(area.center.x, area.center.y, area.center.z);
    math::Vec3 s(area.size.x, area.size.y, area.size.z);
    f32 r = area.rot;
    center = c;
    size = s;
    rot = r;
    as::Context::current()->done();
}

/** The area an NPC follows Mario in. */
static void GetTraceParam(NpcHandle handle, math::Vec3& center, math::Vec3& size, f32& rot) {
    Npc* npc = handle.operator->();
    const wld::fld::npc::NpcArea& area = npc->m_TraceArea;
    math::Vec3 c(area.center.x, area.center.y, area.center.z);
    math::Vec3 s(area.size.x, area.size.y, area.size.z);
    f32 r = area.rot;
    center = c;
    size = s;
    rot = r;
    as::Context::current()->done();
}

/** What an NPC does as it follows Mario, or "". */
static as::string GetTraceActionType(NpcHandle handle) {
    as::Context::current()->done();
    const char* type = handle->m_Dispos.traceActionType;
    return as::string(type != nullptr ? type : "");
}

/** Sets how wide and how far an NPC sees. */
static void SetViewParam(NpcHandle handle, f32 angle, f32 dist) {
    Npc* npc = handle.operator->();
    npc->m_View.angle = angle;
    npc->m_View.dist = dist;
    npc->m_View.useDir = false;
    npc->m_View.top = 0.0f;
    npc->m_View.bottom = 0.0f;
    as::Context::current()->done();
}

/** Sets how wide and how far an NPC sees; `useDir` sets whether the way it faces counts. */
static void SetViewParamEx(NpcHandle handle, f32 angle, f32 dist, bool useDir) {
    Npc* npc = handle.operator->();
    npc->m_View.angle = angle;
    npc->m_View.dist = dist;
    npc->m_View.top = 0.0f;
    npc->m_View.bottom = 0.0f;
    npc->m_View.useDir = useDir;
    as::Context::current()->done();
}

/** Keeps Mario from talking to an NPC. */
static void DisableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags &= ~wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

/** Lets Mario talk to an NPC. */
static void EnableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

/** Lets an NPC run a function as Mario comes near, without a balloon. */
static void EnableRangeAction(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_RangeAction = true;
    npc->setAccessBalloonType(0, 0);
}

/** Ends EnableRangeAction. */
static void DisableRangeAction(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_RangeAction = false;
}

/** Keeps an NPC from falling. */
static void DisableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = true;
}

/** Lets an NPC fall. */
static void EnableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = false;
}

/** The items an NPC of this kind leaves on the field, or "". */
static as::string GetFieldExitItemSet(NpcHandle handle) {
    as::Context::current()->done();
    const char* set = handle->m_Data->fieldExitItemSet;
    if (set != nullptr) {
        return as::string(set);
    }
    return as::string("");
}

/** Whether an NPC was added after the map began. */
static bool IsAdditionalEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ActionWork.m_AdditionalEntry;
}

/** Takes an NPC's children off the map. */
static void ExitChild(NpcHandle handle) {
    Npc* npc = handle.get();
    if (npc != nullptr) {
        npc->exitChild();
    }
    as::Context::current()->done();
}

/** Whether an NPC belongs to another one. */
static bool IsChild(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    return npc != nullptr ? npc->m_IsChild : false;
}

/** Ends ForceFind. */
static void AutoFind(NpcHandle handle) {
    handle->m_FindManually = false;
    as::Context::current()->done();
}

/** Puts an NPC into the event state `event_state_type`. */
static void BeginEvent(NpcHandle handle, s32 event_state_type) {
    handle->beginEvent(event_state_type);
    as::Context::current()->done();
}

/** Ends an NPC's event state. */
static void EndEvent(NpcHandle handle) {
    handle->endEvent();
    as::Context::current()->done();
}

/** Why an NPC has gone or goes, 0 if it does not. */
static s32 GetExitReason(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ExitReason;
}

/** Lets an NPC go for `reason`. */
static void ChangeStateExit(NpcHandle handle, s32 reason) {
    handle->changeStateExit(reason);
    as::Context::current()->done();
}

/** Sets whether an NPC does not wait during events. */
static void SetDisableEventWait(NpcHandle handle, bool disable) {
    handle->setDisableEventWait(disable);
    as::Context::current()->done();
}

/** Sets whether an NPC hits the map. */
static void SetCheckToHitMap(NpcHandle handle, bool enable) {
    handle->setCheckToHitMap(enable);
    as::Context::current()->done();
}

/** Sets whether an NPC looks for the ground. */
static void SetCheckToHitMapLower(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

/** Sets whether an NPC looks for ceilings. */
static void SetCheckToHitMapUpper(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapUpper(enable);
    as::Context::current()->done();
}

/** Sets whether an NPC looks for walls. */
static void SetCheckToHitMapSide(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

/** Sets whether an NPC looks for the ground from higher up. */
static void setCheckMapLowerPosHigh(NpcHandle handle, bool enable) {
    Npc* npc = handle.operator->();
    npc->m_MapCheckFlags = (npc->m_MapCheckFlags & ~wld::fld::npc::MAP_CHECK_LOWER_POS_HIGH) |
                           (enable ? wld::fld::npc::MAP_CHECK_LOWER_POS_HIGH : 0);
    as::Context::current()->done();
}

/** Keeps an NPC from pushing the player. */
static void SetHitShapeNoPushForPlayer(NpcHandle handle) {
    wld::chr::FindPart(handle->m_HitShape, ".")->m_BlocksMask &= ~1u;
    as::Context::current()->done();
}

/** Keeps what an NPC does first, to come back to it. */
static void PushActionFirst(NpcHandle handle) {
    handle->pushActionFirst();
    as::Context::current()->done();
}

/** Gives an NPC what it did before: its state, motion and direction, as asked for. */
static void PopActionPrev(NpcHandle handle, bool state, bool anime, bool dir, bool prev_clear) {
    handle->popActionPrev(state, anime, dir, prev_clear);
    as::Context::current()->done();
}

/** Ends the motion an NPC had before, unless it is `except`. */
static void PeriodActionPrevAnim(NpcHandle handle, const as::string& except) {
    handle.get()->periodActionPrevAnim(except.c_str());
    as::Context::current()->done();
}

/** Lets an NPC show its motion for the start of a battle. */
static void EnableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = false;
    as::Context::current()->done();
}

/** Keeps an NPC from showing its motion for the start of a battle. */
static void DisableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = true;
    as::Context::current()->done();
}

/** Sets how long an NPC waits between its walks. */
static void SetProwlInterval(NpcHandle handle, f32 interval) {
    as::Context::current()->done();
    handle->m_ProwlInterval = interval;
}

/** How long an NPC waits between its walks. */
static f32 GetProwlInterval(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    return npc->m_Dispos.npcId != nullptr ? npc->m_ProwlInterval : 0.0f;
}

/** Moves the area an NPC walks about in. */
static void SetProwlAreaPos(NpcHandle handle, math::Vec3 v) {
    // FAKE: the handle looked up by hand, with the object as a pointer to bytes, so that the address of
    // center.z is worked out in one step from the NPC's; through the struct it follows x's and y's.
    u32 index = handle.m_Index;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[index];
    u8* object = reinterpret_cast<u8*>(slot.object);
    u8* base = slot.serial == handle.m_Serial ? object : nullptr;
    nn::util::Vector3fType pos = v;
    vst1_f32(&reinterpret_cast<Npc*>(base)->m_ProwlArea.center.x, vget_low_f32(pos._v));
    vst1q_lane_f32(reinterpret_cast<f32*>(base + 0x235c), pos._v, 2);
    as::Context::current()->done();
}

/** The point an NPC walks to next. */
static s32 GetProwlOrder(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ProwlState.m_Order;
}

/** How many points an NPC's walk can have. */
static s32 GetProwlPointCount(NpcHandle handle) {
    as::Context::current()->done();
    return wld::fld::npc::PROWL_POINT_MAX;
}

/** Sets the point an NPC walks to next. */
static void SetProwlOrder(NpcHandle handle, s32 index) {
    as::Context::current()->done();
    handle->m_ProwlState.m_Order = index;
    handle->m_ProwlState.m_OrderSet = true;
}

/** Starts noting an NPC's way. */
static void StartTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = true;
}

/** Stops noting an NPC's way. */
static void EndTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = false;
}

/** Sets whether an NPC stops following Mario at the end of its own area. */
static void SetTraceProwlEnd(NpcHandle handle, bool in_prowl_end) {
    as::Context::current()->done();
    handle->setTraceProwlEnd(in_prowl_end);
}

/** Moves the balloon that shows that Mario can talk to an NPC. */
static void SetTalkableIconOffset(NpcHandle handle, math::Vec3 offset) {
    math::Vec3 iconOffset = offset;
    handle->m_TalkableIconOffset = iconOffset;
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPeraLUT(NpcHandle handle, const as::string& set_lut) {
    as::Context::current()->done();
}

/** Sets the reaction flags `flg` of an NPC. */
static void SetReactionFlg(NpcHandle handle, u32 flg) {
    handle->m_ReactionFlags |= flg;
    as::Context::current()->done();
}

/** Marks an NPC as walking about. */
static void SetUrouroMoving(NpcHandle handle, bool flg) {
    handle->setUrouroMoving(flg);
    as::Context::current()->done();
}

/** Sets the sound of stepping on an NPC. */
static void SetStumpSE(NpcHandle handle, as::string stump_se) {
    Npc* npc = handle.get();
    const char* se = stump_se.c_str();
    if (se != nullptr) {
        npc->m_StumpSE = se;
    } else {
        npc->m_StumpSE = "";
    }
    as::Context::current()->done();
}

/** Sets the motion of an NPC while Mario talks to it. */
static void SetAnimeOnTalk(NpcHandle handle, const as::string& anime) {
    Npc* npc = handle.get();
    const char* name = anime.c_str();
    if (name != nullptr) {
        npc->m_AnimeOnTalk = name;
    } else {
        npc->m_AnimeOnTalk = "";
    }
    as::Context::current()->done();
}

/** The motion of an NPC that is hurt. */
static as::string GetDamageAnim(NpcHandle handle) {
    as::Context::current()->done();
    const std::string& anim = handle->m_DamageAnim;
    bool empty = anim.empty();
    const char* name = anim.c_str();
    return as::string(empty ? "\u30c0\u30e1\u30fc\u30b8" : name);
}

/** Sets the motion of an NPC that is hurt. */
static void SetDamageAnim(NpcHandle handle, as::string damage_anim) {
    Npc* npc = handle.get();
    {
        std::string anim(damage_anim.c_str());
        npc->m_DamageAnim = anim;
    }
    as::Context::current()->done();
}

/** The battle an NPC starts. */
static as::string GetBattleSetID(NpcHandle handle) {
    as::Context::current()->done();
    return as::string(handle->m_BattleSetId.c_str());
}

/** Sets the battle an NPC starts. */
static void SetBattleSetID(NpcHandle handle, const as::string& battle_set_id) {
    handle.get()->setBattleSetId(battle_set_id.c_str());
    as::Context::current()->done();
}

/** Sets the battle an NPC starts, without a choice between battles. */
static void SetBattleSetID_Direct(NpcHandle handle, const as::string& battle_set_id) {
    handle.get()->setBattleSetIdDirect(battle_set_id.c_str());
    as::Context::current()->done();
}

/** How the battle with an NPC of this kind begins, or "". */
static as::string GetEncountPattern(NpcHandle handle) {
    as::Context::current()->done();
    if (handle.m_Index != util::HANDLE_INDEX_NONE) {
        const auto* data = handle->m_Data;
        if (data != nullptr && data->encountPattern != nullptr) {
            return as::string(data->encountPattern);
        }
    }
    return as::string();
}

/** The sound of jumping on an NPC, or "". */
static as::string GetStampSE(NpcHandle handle) {
    as::string se("");
    if (handle.m_Index != util::HANDLE_INDEX_NONE) {
        const auto* data = handle->m_Data;
        if (data != nullptr && data->stampSE != nullptr) {
            se = data->stampSE;
        }
    }
    as::Context::current()->done();
    return se;
}

/** The sound of hitting an NPC with the hammer, or "". */
static as::string GetHammerSE(NpcHandle handle) {
    as::string se("");
    if (handle.m_Index != util::HANDLE_INDEX_NONE) {
        const auto* data = handle->m_Data;
        if (data != nullptr && data->hammerSE != nullptr) {
            se = data->hammerSE;
        }
    }
    as::Context::current()->done();
    return se;
}

/** The sound of beating an NPC, or "". */
static as::string GetDeadSE(NpcHandle handle) {
    as::string se("");
    if (handle.m_Index != util::HANDLE_INDEX_NONE) {
        const auto* data = handle->m_Data;
        if (data != nullptr && data->deadSE != nullptr) {
            se = data->deadSE;
        }
    }
    as::Context::current()->done();
    return se;
}

/** The sound of an NPC's spikes, or "". */
static as::string GetTogeSE(NpcHandle handle) {
    as::string se("");
    if (handle.m_Index != util::HANDLE_INDEX_NONE) {
        const auto* data = handle->m_Data;
        if (data != nullptr && data->togeSE != nullptr) {
            se = data->togeSE;
        }
    }
    as::Context::current()->done();
    return se;
}

/** Whether an NPC is marked as walking about. */
static bool IsUrouroMoving(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_UrouroMoving;
}

/** Brings a beaten NPC back to its first place. */
static void SetAlive(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Dispos.setDefeat(false);
    math::Vec3 pos = npc->m_FirstPos;
    npc->m_Position = pos;
    npc->m_Dir = npc->m_FirstDir;
    if (!npc->m_Dispos.invisible) {
        npc->show();
    }
}

/** Whether an NPC is on the map and not beaten. */
static bool IsAlive(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    if (npc == nullptr || npc->m_Dead) {
        return false;
    }
    if (!npc->m_Undead && npc->m_ExitReason != 0) {
        return false;
    }
    return true;
}

/** Whether an NPC is on the map, not beaten, and not marked as beaten for good. */
static bool IsAliveNoDefeat(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    if (npc == nullptr || npc->m_Dead) {
        return false;
    }
    if (!npc->m_Undead && npc->m_ExitReason != 0) {
        return false;
    }
    return !npc->m_Dispos.isDefeated();
}

/** Lets an NPC run its main function again. */
static void RunMain(NpcHandle handle) {
    as::Context::current()->done();
    handle.get()->changeState(wld::fld::npc::NPC_STATE_NORMAL, false);
    Npc* npc = handle.operator->();
    if (npc->m_StateReady) {
        npc->m_ActionWork.m_ActionType = wld::fld::npc::ACTION_TYPE_MAIN;
        npc->m_ActionScripts.run(wld::fld::npc::ACTION_TYPE_MAIN, npc->m_ActionRunCtrl);
    }
}

/** Points the main action at the function `func_name` of the running script. */
static inline void SetMainFunc(Npc* npc, const as::string& func_name) {
    wld::chr::ScriptFunc& main = npc->m_ActionWork.m_Actions[wld::fld::npc::ACTION_TYPE_MAIN];
    const char* name = func_name.c_str();
    as::ScriptHandle script = CurrentScript();
    main.m_FuncName = name;
    if (script.get() != nullptr) {
        main.m_Script = script;
    }
}

/** Sets an NPC's main function and runs it. */
static void SwitchMain(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    SetMainFunc(npc, func_name);
    if (npc->m_StateReady) {
        npc->m_ActionWork.m_ActionType = wld::fld::npc::ACTION_TYPE_MAIN;
        npc->m_ActionScripts.run(wld::fld::npc::ACTION_TYPE_MAIN, npc->m_ActionRunCtrl);
    }
}

/** Sets an NPC's main function without running it. */
static void SwitchMainNoExecute(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    SetMainFunc(handle.get(), func_name);
}

/** Lets an NPC be hit as something that is thrown and bounces. */
static void SetEnableCollision_BoundWeapon(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_BOUND;
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_WEAPON;
    handle->setCheckToHitMapUpper(true);
    handle->setCheckToHitMapLower(true);
    handle->setCheckToHitMapSide(true);
    as::Context::current()->done();
}

/** Whether Mario stands outside the NPC's trace area. */
static bool CheckOutsideTrace(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    return !wld::fld::npc::IsInsideArea(npc->m_TraceArea, mario);
}

/** Sets the area an NPC walks about in. */
static void SetProwlParam(NpcHandle handle, math::Vec3 center, math::Vec3 size, f32 rot) {
    // Read like SetTraceParam: the coordinates first, the handle without its empty tests.
    f32 cx = center.get_x();
    f32 cy = center.get_y();
    f32 cz = center.get_z();
    f32 sx = size.get_x();
    f32 sy = size.get_y();
    f32 sz = size.get_z();
    Npc* npc = handle.operator->();
    wld::fld::npc::NpcArea& area = npc->m_ProwlArea;
    area.center.x = cx;
    area.center.y = cy;
    area.center.z = cz;
    area.size.x = sx;
    area.size.y = sy;
    area.size.z = sz;
    area.rot = rot;
    // The corners of the area, turned about the y axis.
    // BUG: the angle is taken from the prowl state's step (m_ProwlState.m_Step), not from `rot`.
    s32 step = npc->m_ProwlState.m_Step;
    math::Mtx43 mtx = math::Mtx43::Identity();
    f32 turn = static_cast<f32>(step);
    f32 radian = (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * turn;
    mtx.SetRotate(math::Vec3(0.0f, radian, 0.0f));
    math::Vec3 c(cx, cy, cz);
    npc->m_ProwlState.m_Points[0] = c + mtx.TransformNormal(math::Vec3(-sx, 0.0f, -sz));
    npc->m_ProwlState.m_Points[1] = c + mtx.TransformNormal(math::Vec3(sx, 0.0f, -sz));
    npc->m_ProwlState.m_Points[2] = c + mtx.TransformNormal(math::Vec3(sx, 0.0f, sz));
    npc->m_ProwlState.m_Points[3] = c + mtx.TransformNormal(math::Vec3(-sx, 0.0f, sz));
    as::Context::current()->done();
}

/** Sets the area an NPC follows Mario in. */
static void SetTraceParam(NpcHandle handle, math::Vec3 center, math::Vec3 size, f32 rot) {
    f32 cx = center.get_x();
    f32 cy = center.get_y();
    f32 cz = center.get_z();
    f32 sx = size.get_x();
    f32 sy = size.get_y();
    f32 sz = size.get_z();
    Npc* npc = handle.get();
    wld::fld::npc::NpcArea& area = npc->m_TraceArea;
    area.center.x = cx;
    area.center.y = cy;
    area.center.z = cz;
    area.size.x = sx;
    area.size.y = sy;
    area.size.z = sz;
    area.rot = rot;
    as::Context::current()->done();
}

/** Gives an NPC its first sight back. */
static void ResetViewParam(NpcHandle handle) {
    Npc* npc = handle.get();
    const wld::fld::npc::NpcData* data = npc->m_Data;
    const f32* angle = npc->m_Dispos.viewAngle != 0.0f ? &npc->m_Dispos.viewAngle : &data->viewAngle;
    const f32* dist = npc->m_Dispos.viewDist != 0.0f ? &npc->m_Dispos.viewDist : &data->viewDist;
    npc->m_View.angle = *angle;
    const f32* top = npc->m_Dispos.viewTop != 0.0f ? &npc->m_Dispos.viewTop : &data->viewTop;
    npc->m_View.dist = *dist;
    const f32* bottom =
        npc->m_Dispos.viewBottom != 0.0f ? &npc->m_Dispos.viewBottom : &data->viewBottom;
    npc->m_View.top = *top;
    npc->m_View.bottom = *bottom;
    as::Context::current()->done();
}

/** Copies an area field by field. */
static inline void CopyArea(wld::fld::npc::NpcArea& dst, const wld::fld::npc::NpcArea& src) {
    dst.center.x = src.center.x;
    dst.center.y = src.center.y;
    dst.center.z = src.center.z;
    dst.size.x = src.size.x;
    dst.size.y = src.size.y;
    dst.size.z = src.size.z;
    dst.rot = src.rot;
}

/** Gives an NPC the first area it walks about in back. */
static void ResetProwlParam(NpcHandle handle) {
    Npc* npc = handle.get();
    CopyArea(npc->m_ProwlArea, npc->m_Dispos.prowlArea);
    npc->m_ProwlState.m_Type = npc->m_Dispos.prowlType;
    as::Context::current()->done();
}

/** Gives an NPC the first area it follows Mario in back. */
static void ResetTraceParam(NpcHandle handle) {
    Npc* npc = handle.get();
    CopyArea(npc->m_TraceArea, npc->m_Dispos.traceArea);
    as::Context::current()->done();
}

/** Sets the script functions an NPC runs as Mario comes near and as he leaves. */
static void SetRangeActionFunc(NpcHandle handle, as::string enter_func, as::string leave_func) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    std::string enter(enter_func.c_str());
    std::string leave(leave_func.c_str());
    npc->m_RangeActionEnterFunc = enter;
    npc->m_RangeActionLeaveFunc = leave;
}

/** The record of the map's "wld::fld::data::s_disposNpc" table called `dispos_id`, or null. */
static inline const DisposNpc* FindDispos(const as::string& dispos_name) {
    wld::res::ResElf* elf = wld::fld::g_Manager->m_NpcElf.get();
    fs::ElfFile* file = elf != nullptr ? elf->m_File : nullptr;
    const char* dispos_id = dispos_name.c_str();
    const DisposNpc* record =
        static_cast<const DisposNpc*>(file->getSymbol("wld::fld::data::s_disposNpc"));
    if (record == nullptr) {
        return nullptr;
    }
    for (; record->name != nullptr; record++) {
        if (std::strcmp(record->name, dispos_id) == 0) {
            return record;
        }
    }
    return nullptr;
}

/** Enters the NPC of the record `dispos_id`, at `pos` and turned to `dir` when they are forced. */
// FAKE: always_inline: the game has it inlined, and clang would keep a call.
static inline __attribute__((always_inline)) NpcHandle EntryRecord(const as::string& dispos_id, bool force_invisible, bool force_pos,
                                                                   const math::Vec3& pos, bool force_dir, f32 dir) {
    const DisposNpc* record = FindDispos(dispos_id);
    if (record == nullptr) {
        return NpcHandle();
    }
    EntryData data;
    data.forceDir = false;
    data.defeated = false;
    data.forcePos = false;
    data.dispos = record;
    data.script = wld::fld::g_Manager->m_GmapManager->getGmap();
    data.name = record->name;
    data.fromDispos = true;
    data.forceInvisible = force_invisible;
    if (force_pos) {
        data.forcePos = true;
        data.pos.x = pos.get_x();
        data.pos.y = pos.get_y();
        data.pos.z = pos.get_z();
    }
    if (force_dir) {
        data.forceDir = true;
        data.dir = dir;
    }
    return wld::fld::g_Manager->m_NpcManager->entry(&data);
}

/**
 * Brings in the NPC the map data `record` describes; position and direction can be given instead of the
 * record's.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static inline __attribute__((always_inline)) NpcHandle EntryDispos(const DisposNpc* record, bool force_invisible,
                                                                   bool force_pos, const math::Vec3& pos, bool force_dir,
                                                                   f32 dir) {
    if (record == nullptr) {
        return NpcHandle();
    }
    EntryData data;
    data.forceDir = false;
    data.defeated = false;
    data.forcePos = false;
    data.fromDispos = false;
    data.dispos = record;
    data.script = wld::fld::g_Manager->m_GmapManager->getGmap();
    data.name = record->name;
    if (force_pos) {
        data.forcePos = true;
        data.pos.x = pos.get_x();
        data.pos.y = pos.get_y();
        data.pos.z = pos.get_z();
    }
    if (force_dir) {
        data.forceDir = true;
        data.dir = dir;
    }
    data.fromDispos = true;
    data.forceInvisible = force_invisible;
    return wld::fld::g_Manager->m_NpcManager->entry(&data);
}

/** Puts the NPC `dispos_id` of the map's list on the map. */
static NpcHandle Entry(as::string& dispos_id, bool force_invisible) {
    as::Context::current()->done();
    return EntryDispos(FindDispos(dispos_id), force_invisible, false, math::Vec3::Zero(), false, 0.0f);
}

/** Puts the NPC `dispos_id` of the map's list on the map at the place `force_pos`. */
static NpcHandle Entry(as::string& dispos_id, bool force_invisible, const math::Vec3& force_pos) {
    as::Context::current()->done();
    return EntryRecord(dispos_id, force_invisible, true, force_pos, false, 0.0f);
}

/** Puts the NPC `dispos_id` of the map's list on the map at the place `force_pos`, facing `force_dir`. */
static NpcHandle Entry(as::string& dispos_id, bool force_invisible, const math::Vec3& force_pos,
                       f32 force_dir) {
    as::Context::current()->done();
    return EntryRecord(dispos_id, force_invisible, true, force_pos, true, force_dir);
}

/** The cleared entry record every Entry native starts from. */
static inline void ClearEntryData(EntryData& data) {
    data.name = nullptr;
    data.script = nullptr;
    data.forcePos = false;
    data.forceDir = false;
    data.forceInvisible = false;
    data.fromDispos = false;
    data.defeated = false;
}

/** Enters an NPC from a script's DisposData: the data becomes a dispos record of the map. */
static NpcHandle EntryDispos(DisposData& dispos, bool force_pos, const math::Vec3& pos, bool force_dir,
                             f32 dir) {
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    dispos.dataName = gmap->m_Data->m_MapId;
    DisposNpc record;
    std::memset(&record.notPlaced, 0, sizeof(record) - offsetof(DisposNpc, notPlaced));
    record.dataName = dispos.dataName.c_str_or_null();
    record.name = dispos.name.c_str_or_null();
    record.npcId = dispos.npcId.c_str_or_null();
    record.pos.x = dispos.pos.x;
    record.pos.y = dispos.pos.y;
    record.pos.z = dispos.pos.z;
    record.rot = dispos.rot;
    record.invisible = dispos.invisible;
    record.enemy = dispos.enemy;
    record.btlSetId = dispos.btlSetId.c_str_or_null();
    record.defeatFlagKind = dispos.defeatFlagKind.c_str_or_null();
    record.mapCheck = dispos.mapCheck;
    record.traceHitOff = dispos.traceHitOff;
    record.viewAngle = dispos.viewAngle;
    record.viewDist = dispos.viewDist;
    record.viewTop = dispos.viewTop;
    record.viewBottom = dispos.viewBottom;
    record.viewLineDisabled = dispos.viewLineDisabled;
    // The areas go over as blocks: the prowl area with its type (0x20 bytes), the trace area with its
    // type and action type (0x28 bytes).
    std::memcpy(&record.prowlArea, &dispos.prowlCenter, sizeof(wld::fld::npc::NpcArea) + sizeof(s32));
    std::memcpy(&record.traceArea, &dispos.traceCenter,
                sizeof(wld::fld::npc::NpcArea) + sizeof(s32) + sizeof(const char*));
    record.distanceHideLength = dispos.distanceHideLength;
    record.reserved_10c = dispos.reserved_fc;
    record.reserved_110 = dispos.reserved_100;
    record.funcInit = dispos.funcInit.c_str_or_null();
    record.funcEntry = dispos.funcEntry.c_str_or_null();
    record.funcMain = dispos.funcMain.c_str_or_null();
    record.funcTalk = dispos.funcTalk.c_str_or_null();
    record.funcAction = dispos.funcAction.c_str_or_null();
    record.funcExit = dispos.funcExit.c_str_or_null();
    record.funcEscape = dispos.funcEscape.c_str_or_null();

    EntryData data;
    ClearEntryData(data);
    data.dispos = &record;
    data.script = wld::fld::g_Manager->m_GmapManager->getGmap();
    data.name = record.name;
    data.fromDispos = true;
    if (force_pos) {
        data.forcePos = true;
        data.pos.x = pos.get_x();
        data.pos.y = pos.get_y();
        data.pos.z = pos.get_z();
    }
    if (force_dir) {
        data.forceDir = true;
        data.dir = dir;
    }
    return wld::fld::g_Manager->m_NpcManager->entry(&data);
}

/** Puts an NPC with the script's own record on the map. */
static NpcHandle EntryGenerate(DisposData& dispos) {
    as::Context::current()->done();
    return EntryDispos(dispos, false, math::Vec3::Zero(), false, 0.0f);
}

/** Puts an NPC with the script's own record on the map at the place `force_pos`. */
static NpcHandle EntryGenerate(DisposData& dispos, const math::Vec3& force_pos) {
    as::Context::current()->done();
    return EntryDispos(dispos, true, force_pos, false, 0.0f);
}

/** Puts an NPC with the script's own record on the map at the place `force_pos`, facing `force_dir`. */
static NpcHandle EntryGenerate(DisposData& dispos, const math::Vec3& force_pos, f32 force_dir) {
    as::Context::current()->done();
    return EntryDispos(dispos, true, force_pos, true, force_dir);
}

/** The parent's dispos record under another id and name (EntryChild, EntryNoChild). */
static inline void CopyDispos(DisposNpc& record, Npc* parent, const as::string& id,
                              const as::string& name) {
    record = parent->m_Dispos;
    record.npcId = id.c_str();
    record.name = name.c_str();
}

/** Puts a copy of `parent` on the map, as its child. */
static NpcHandle EntryChild(const as::string& id, const as::string& name, NpcHandle parent) {
    DisposNpc record;
    CopyDispos(record, parent.get(), id, name);
    record.funcInit = nullptr;
    record.funcEntry = nullptr;
    record.funcMain = nullptr;
    record.funcTalk = nullptr;
    record.funcAction = nullptr;
    record.funcExit = nullptr;
    record.funcEscape = nullptr;
    EntryData data;
    ClearEntryData(data);
    data.dispos = &record;
    data.script = wld::fld::g_Manager->m_GmapManager->getGmap();
    data.name = name.c_str();
    data.fromDispos = true;
    NpcHandle child = wld::fld::g_Manager->m_NpcManager->entry(&data);
    parent.get()->addChild(child.get());
    return child;
}

/** Puts a copy of `parent` on the map that does not belong to it. */
static NpcHandle EntryNoChild(const as::string& id, const as::string& name, NpcHandle parent) {
    DisposNpc record;
    CopyDispos(record, parent.get(), id, name);
    record.funcInit = nullptr;
    record.funcEntry = nullptr;
    record.funcMain = nullptr;
    record.funcTalk = nullptr;
    record.funcAction = nullptr;
    record.funcExit = nullptr;
    record.funcEscape = nullptr;
    record.setDefeat(false);
    EntryData data;
    ClearEntryData(data);
    data.dispos = &record;
    data.script = wld::fld::g_Manager->m_GmapManager->getGmap();
    data.name = name.c_str();
    data.fromDispos = true;
    return wld::fld::g_Manager->m_NpcManager->entry(&data);
}

/** Waits until an NPC is loaded. */
static void WaitIsReady(NpcHandle handle) {
    bool ready = handle->m_StateReady;
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return;
    }
    context->done();
}

/** Takes an NPC off the map. */
static void Delete(NpcHandle handle, bool direct) {
    if (handle.get() != nullptr) {
        handle.get()->hide();
        handle.get()->m_ModelLoads.m_Model.get()->m_Visible = false;
        Npc* npc = handle.get();
        if (!direct) {
            npc->changeState(wld::fld::npc::NPC_STATE_ZOMBIE, true);
        } else {
            npc->m_StatusFlags |= wld::chr::STATUS_REMOVABLE;
            if (handle->m_Parent != nullptr) {
                handle->m_Parent->removeChild(handle.operator->());
            }
            handle->m_ExistState = wld::chr::EXIST_STATE_REMOVED;
        }
    }
    as::Context::current()->done();
}

/** The NPC an NPC belongs to. */
static NpcHandle GetParent(NpcHandle handle) {
    as::Context::current()->done();
    return NpcHandle(handle->m_Parent);
}

/** Turns the NPC back to its dispos direction and waits for the paper turn to end. */
static void ResetRotNecessary(NpcHandle handle) {
    bool first = as::Context::running()->isFirstCall();
    Npc* npc = handle.get();
    if (first) {
        npc->m_Dir = npc->m_Dispos.rot;
        as::Context::running()->wait();
        return;
    }
    bool isEnd = npc->m_Direction.isPeraEnd();
    as::Context* context = as::Context::current();
    if (isEnd) {
        context->done();
    } else {
        context->wait();
    }
}

/** Lets an NPC see Mario, wherever he is. */
static void ForceFind(NpcHandle handle) {
    if (sys::GetActiveSystemFlags() == 0) {
        handle->m_FindManually = true;
    }
    as::Context::current()->done();
}

/** Whether an NPC has seen Mario. */
static bool IsStatusFind(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isState(wld::fld::npc::NPC_STATE_FIND_PLAYER);
}

/** Whether an NPC has seen Mario: the same test as IsStatusFind, in spite of the name. */
static bool IsCanceledFind(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isState(wld::fld::npc::NPC_STATE_FIND_PLAYER);
}

/** Whether a running context is held: paused, stopped by the run control, or held by its flags. */
static bool IsHeld(as::Context* context) {
    if (context->m_PauseCount != 0) {
        return true;
    }
    if ((context->m_RunCtrl & context->m_FrameRunCtrl) != 0) {
        return true;
    }
    if ((context->m_HeldRunCtrl & context->m_RunCtrl) != 0) {
        return true;
    }
    if ((context->m_Flags & as::Context::FLAG_HOLD) != 0) {
        return true;
    }
    return (context->m_Flags & (as::Context::FLAG_SUSPENDED | as::Context::FLAG_STEP)) != 0;
}

/** Whether one of an NPC's script functions runs. */
static bool IsRunningAction(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ActionScripts.isBusy();
}

/** Whether an NPC's action is paused. */
static bool IsPausedAction(NpcHandle handle) {
    as::Context::current()->done();
    wld::fld::npc::Npc* npc = static_cast<wld::fld::npc::Npc*>(util::GetHandleObject(handle));
    return wld::chr::IsActionPaused(&npc->m_ActionScripts);
}

/** Whether an NPC's main function runs. */
static bool IsRunningMain(NpcHandle handle) {
    as::Context::current()->done();
    wld::chr::ActionScripts& actions = handle->m_ActionScripts;
    wld::chr::ScriptFunc& main = actions.m_Funcs[wld::fld::npc::ACTION_TYPE_MAIN];
    if (main.m_Started) {
        as::Context* context = main.m_Context.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            return true;
        }
    }
    return actions.m_Last == &main;
}

/** Whether an NPC's main function is paused. */
static bool IsPausedMain(NpcHandle handle) {
    as::Context::current()->done();
    as::Context* main = handle->m_ActionScripts.m_Funcs[wld::fld::npc::ACTION_TYPE_MAIN].m_Context.get();
    if (main == nullptr || main->m_State != as::Context::STATE_RUNNING) {
        return false;
    }
    return IsHeld(main);
}

/** Lets an NPC lose sight of Mario. */
static void ChangeStateLost(NpcHandle handle) {
    handle.get()->changeState(wld::fld::npc::NPC_STATE_LOST_PLAYER, false);
    handle.get()->runAction(wld::fld::npc::ACTION_TYPE_LOST);
    as::Context::current()->done();
}

/** Sets whether an NPC keeps waiting even when Mario can move freely again. */
static inline void SetEventWaitKeep(Npc* npc, bool keep) {
    npc->m_EventWaitKeep = keep;
}

/** Lets an NPC wait during an event. */
static void ChangeStateEventWait(NpcHandle handle, bool manual_mode) {
    if (handle->m_IsEnemy) {
        handle->m_ActionScripts.reset();
        SetEventWaitKeep(handle.get(), manual_mode);
        handle->changeState(wld::fld::npc::NPC_STATE_EVENT_WAIT, false);
    }
    as::Context::current()->done();
}

/** Every character of the NPC manager as an Npc (null for the others). */
static std::list<Npc*> CollectNpcs() {
    auto& chrs = wld::fld::g_Manager->m_NpcManager->m_ChrList;
    std::list<Npc*> npcs;
    for (wld::chr::Chr& chr : chrs) {
        npcs.push_back(wld::chr::DynamicCast<Npc>(&chr));
    }
    return npcs;
}

/** Whether `npc` is gone or not set up. */
// FAKE: taken by reference, so that both fields are read first and the two tests become one.
static inline bool IsGoneOrUnready(const Npc& npc) {
    return npc.m_ExistState == wld::chr::EXIST_STATE_REMOVED || !npc.m_StateReady;
}

/** Lets every NPC wait during an event. */
static void ChangeStateEventWaitAll(bool manual_mode) {
    std::list<Npc*> npcs = CollectNpcs();
    for (Npc* npc : npcs) {
        if (IsGoneOrUnready(*npc) || npc->m_Dead) {
            continue;
        }
        if (!npc->m_Undead && npc->m_ExitReason != 0) {
            continue;
        }
        if (!npc->isVisible() || !npc->m_IsEnemy || npc->m_DisableEventWait || npc->m_StateLocked) {
            continue;
        }
        wld::base::State<Npc>* state = npc->m_StateMachine->m_Current;
        if (state != nullptr && (state->m_Id == wld::fld::npc::NPC_STATE_REACTION ||
                                 state->m_Id == wld::fld::npc::NPC_STATE_REACTION_WIND)) {
            continue;
        }
        SetEventWaitKeep(npc, manual_mode);
        npc->changeState(wld::fld::npc::NPC_STATE_EVENT_WAIT, false);
    }
    as::Context::current()->done();
}

/** Whether the NPC `object` is in the state `id`. */
// FAKE: Npc::isState with the state machine read by its place in the NPC. Read as a member, the state's number
// would not be read again in Npc::changeState, as the game does.
static inline bool IsObjectInState(const util::HandlePtr* object, wld::fld::npc::NpcStateId id) {
    const u8* machine = reinterpret_cast<const u8*>(object) + offsetof(Npc, m_StateMachine);
    const wld::base::State<Npc>* state =
        (*reinterpret_cast<wld::base::StateManager<Npc, wld::fld::npc::NpcStateId>* const*>(machine))->m_Current;
    return state != nullptr && state->m_Id == id;
}

/** Lets an NPC answer to Flurrie's wind. */
static void ChangeStateReactionWind(NpcHandle handle) {
    util::HandlePtr* object = handle.util::HandleBase::get();
    if (!IsObjectInState(object, wld::fld::npc::NPC_STATE_REACTION_WIND)) {
        static_cast<Npc*>(object)->changeState(wld::fld::npc::NPC_STATE_REACTION_WIND, false);
    }
    as::Context::current()->done();
}

/** Forgets the motion and direction an NPC had before. */
static void ClearActionPrev(NpcHandle handle) {
    Npc* npc = handle.get();
    npc->m_PrevAnime = "";
    npc->m_PrevMotion = "";
    npc->m_PrevDir = 0.0f;
    as::Context::current()->done();
}

/** Keeps what an NPC does, for PopActionPrev. */
static void PushActionPrev(NpcHandle handle) {
    static_cast<Npc*>(util::GetHandleObject(handle))->pushActionPrev();
    as::Context::current()->done();
}

/** Ends the motion an NPC had before. */
static void PeriodActionPrevAnim(NpcHandle handle) {
    static_cast<Npc*>(util::GetHandleObject(handle))->periodActionPrevAnim(nullptr);
    as::Context::current()->done();
}

/** Shows an NPC's motion for the start of a battle. */
static void PlayEncountAnim(NpcHandle handle) {
    if (!handle->m_EncountAnimDisabled) {
        handle->changeAnime("静止", 0, 0.0f, false, false);
        wld::base::Model* model = handle->m_ModelLoads.m_Model.get();
        gfx::ModelAnim* anim = model->m_Objs.data()[model->m_CurrentObj]->obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = 1.0f;
        }
    }
    as::Context::current()->done();
}

/** Starts the effect of beating an NPC. */
static void EntryDefeatedEffect(NpcHandle handle) {
    Npc* npc = nullptr;
    const char* effect = nullptr;
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        effect = static_cast<Npc*>(nullptr)->m_Data->defeatedEffect;
    } else {
        util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
        void* obj = slot.object;
        u64 slotSerial = slot.serial;
        u64 serial = handle.m_Serial;
        Npc* npc1 = slotSerial == serial ? static_cast<Npc*>(obj) : nullptr;
        // FAKE: no code; from here on the compiler may not use what it knew about `npc1`.
        FAKE_VALUE(npc1);
        effect = npc1->m_Data->defeatedEffect;
        if (effect != nullptr) {
            // FAKE: no code; the handle is looked up a second time, with its tests.
            FAKE_VALUE_VOLATILE(obj);
            if (obj != nullptr) {
                FAKE_VALUE(slotSerial);
                FAKE_VALUE(serial);
                npc = slotSerial == serial ? static_cast<Npc*>(obj) : nullptr;
                FAKE_VALUE_VOLATILE(npc);
            }
        }
    }
    if (effect != nullptr) {
        npc->entryEffect(effect, math::Vec3::Zero());
    }
    as::Context::current()->done();
}

/** Whether an NPC does not walk about. */
static bool IsNoProwl(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    if (npc->m_ProwlDisabled || npc->m_Dispos.npcId == nullptr) {
        return true;
    }
    if (npc->m_Dispos.prowlArea.size.x == 0.0f) {
        // FAKE: the handle is looked up again by hand, apart from `npc` above.
        util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
        u64 serial = handle.m_Serial;
        FAKE_VALUE(serial);
        Npc* npc2 = slot.serial == serial ? static_cast<Npc*>(slot.object) : nullptr;
        FAKE_VALUE(npc2);
        return npc2->m_Dispos.prowlArea.size.z == 0.0f;
    }
    return false;
}

/** A wait of 1000 to 1500 frames between two prowl moves, or 0 for an NPC without a prowl route. */
static f32 GetProwlIntervalWithRandom(NpcHandle handle) {
    as::Context::current()->done();
    if (handle.get()->m_Dispos.npcId == nullptr) {
        return 0.0f;
    }
    std::uniform_int_distribution<s32> dist(0, 500);
    return dist(math::g_RandomEngine) + 1000.0f;
}

/** The walk core of the chr Walk* natives (src/script/chr_move.cpp). */
void WalkMain(wld::chr::ChrHandle handle, math::Vec3 pos, math::RoundedNonuniformSpline* rnsPos,
              math::Vec3 dir, bool height, f32 msec, f32 dist, bool alwaysWalk, const char* walkAnime,
              const char* runAnime);
// FAKE: WalkMain called through a type that takes the handle and the vectors as the pointers they are passed
// as and promises not to keep the handle. In the game the link finds that out by itself.
using WalkMainNoEscape = void (*)(__attribute__((noescape)) wld::chr::ChrHandle* handle,
                                  math::Vec3* pos,
                                  math::RoundedNonuniformSpline* rnsPos,
                                  math::Vec3* dir, bool height, f32 msec, f32 dist,
                                  bool alwaysWalk, const char* walkAnime, const char* runAnime);

/** An angle in degrees brought into [0, 360). */
static inline f32 NormalizeDegree(f32 degree) {
    return std::fmod(std::fmod(degree, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

/**
 * Turns the NPC to face along `vec` (on the xz plane); the model follows unless it turns its own way, a 3D
 * one facing the other side.
 */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) static void SetDirToVec(Npc* npc, math::Vec3 vec) {
    f32 x = vec.get_x();
    f32 z = vec.get_z();
    f32 radian = nn::util::Atan2Est(x, -z);
    f32 dir = NormalizeDegree(radian * (nn::util::detail::FloatDegree180 / nn::util::detail::FloatPi));
    npc->m_Dir = dir;
    s32 peraType = npc->m_Direction.m_PeraType;
    if (peraType == wld::chr::PeraType_Nothing) {
        npc->m_Rot.set_y(dir);
    } else if (peraType == wld::chr::PeraType_3D) {
        npc->m_Rot.set_y(NormalizeDegree(dir + 180.0f));
    }
}

/** The prowl point `index`, wrapped into the PROWL_POINT_MAX points. */
static inline const math::Vec3& ProwlPoint(Npc* npc, s32 index) {
    while (index < 0) {
        index += wld::fld::npc::PROWL_POINT_MAX;
    }
    while (index >= wld::fld::npc::PROWL_POINT_MAX) {
        index -= wld::fld::npc::PROWL_POINT_MAX;
    }
    return npc->m_ProwlState.m_Points[static_cast<u32>(index)];
}

/** Point `idx` of an NPC's walk. */
static math::Vec3 GetProwlPoint(NpcHandle handle, s32 idx) {
    as::Context::current()->done();
    return ProwlPoint(handle.get(), idx);
}

/**
 * Where the NPC prowls to next: the next point of a line, or a random place of the area (turned by its rot).
 * `dir` is the way to it, and the NPC is turned to it; returns how far it is (0, with nothing set, when it
 * has no prowl).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline f32 NextProwlPos(NpcHandle& handle, Npc* npc,
                                                              const wld::fld::npc::NpcArea& area,
                                                              math::Vec3& pos, math::Vec3& dir) {
    f32 dist;
    switch (handle.get()->m_ProwlState.m_Type) {
    case PROWL_TYPE_AREA: {
        std::uniform_real_distribution<f32> distX(-area.size.x, area.size.x);
        f32 x = distX(math::g_RandomEngine);
        std::uniform_real_distribution<f32> distZ(-area.size.z, area.size.z);
        f32 z = distZ(math::g_RandomEngine);
        f32 radian = -area.rot * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 sin = std::sin(radian);
        f32 cos = std::cos(radian);
        f32 px = area.center.x + (cos * x - sin * z);
        f32 pz = area.center.z + (sin * x + cos * z);
        pos = math::Vec3(px, npc->m_Position.get_y(), pz);
        dir = pos - npc->m_Position;
        dist = dir.Length();
        dir.Normalize();
        break;
    }
    case PROWL_TYPE_LINE:
        npc->nextProwlPoint();
        pos = ProwlPoint(npc, npc->m_ProwlState.m_Order);
        dir = pos - npc->m_Position;
        dist = dir.Length();
        dir.Normalize();
        break;
    default:
        return 0.0f;
    }
    SetDirToVec(npc, dir);
    return dist;
}

/** Walks the NPC to its next prowl position. */
static void AutoProwl(NpcHandle handle) {
    wld::fld::npc::NpcArea area = handle.get()->m_ProwlArea;
    math::Vec3 dir = math::Vec3::Zero();
    math::Vec3 pos = math::Vec3::Zero();
    Npc* npc = handle.operator->();
    if (!npc->m_ProwlDisabled) {
        bool floating = npc->m_Floating;
        if (npc->isVisible()) {
            f32 dist = 0.0f;
            if (as::Context::running()->isFirstCall()) {
                dist = NextProwlPos(handle, npc, area, pos, dir);
                // FAKE: no code; keeps the handle's lookup below from being done early where there is no
                // prowl.
                FAKE_BARRIER();
                handle.get()->m_UrouroMoving = true;
            }
            wld::chr::ChrHandle chr(handle.get());
            math::Vec3 to = pos;
            math::Vec3 way = dir;
            reinterpret_cast<WalkMainNoEscape>(&WalkMain)(&chr, &to, nullptr, &way, floating, 0.0f, dist,
                                                          false, nullptr, nullptr);
            return;
        }
    }
    as::Context::current()->done();
}

/** The next place an NPC walks to. */
static math::Vec3 GetProwlPos(NpcHandle handle) {
    wld::fld::npc::NpcArea area = handle.get()->m_ProwlArea;
    math::Vec3 dir = math::Vec3::Zero();
    math::Vec3 pos = math::Vec3::Zero();
    Npc* npc = handle.get();
    as::Context::current()->done();
    NextProwlPos(handle, npc, area, pos, dir);
    return pos;
}

/**
 * The object of a handle whose index is not tested for "none": the slot's null-object check and the serial
 * compare only (the lookup of IsOutsideProwl).
 */
template <class T>
static T* GetNoIndexTest(const util::Handle<T>& handle) {
    u32 index = handle.m_Index;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    return slot.serial == handle.m_Serial ? static_cast<T*>(slot.object) : nullptr;
}

/** Whether an NPC is outside the area it walks about in. */
static bool IsOutsideProwl(NpcHandle handle) {
    as::Context::current()->done();
    wld::fld::npc::NpcArea area = GetNoIndexTest(handle)->m_ProwlArea;
    return !wld::fld::npc::IsInsideArea(area, handle.operator->());
}

/** Whether an NPC is outside the area it follows Mario in. */
static bool IsOutsideTrace(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    return !wld::fld::npc::IsInsideArea(npc->m_TraceArea, npc);
}

// The hit groups ReturnTraceWalk takes the NPC out of while it walks back.
static const u32 TRACE_WALK_HIT_GROUPS = 0x8002;

/**
 * Walks the NPC back along its trace record, one recorded position after the other, until it reaches the
 * first (or, with `in_prowl_end`, its prowl area).
 */
static void ReturnTraceWalk(NpcHandle handle, bool in_prowl_end) {
    Npc* npc = handle.get();
    // FAKE: no code; the three objects looked up below are hidden from the optimiser, so that each keeps its
    // tests.
    FAKE_VALUE(npc);
    if (npc->m_TracePoints.empty()) {
        if (npc->m_Dispos.traceHitOff) {
            collision::object::ObjRoot* shape = npc->m_HitShape;
            shape->setCollideMask(shape->m_CollideMask | TRACE_WALK_HIT_GROUPS);
        }
        as::Context::current()->done();
        return;
    }
    f32 speed = npc->m_MoveSpeed;
    if (as::Context::running()->isFirstCall()) {
        Npc* walker = handle.operator->();
        if (!walker->m_FixAnime) {
            f32 moveSpeed = walker->m_MoveSpeed;
            f32 animeSpeed = speed < 0.0f ? moveSpeed : speed;
            if (walker->m_RunSpeed <= animeSpeed) {
                walker->changeAnime("走り", 0, 0.0f, false, false);
            } else {
                walker->changeAnime("歩き", 0, 0.0f, false, false);
            }
        }
        Npc* hit = handle.get();
        // FAKE: no code; from here on the compiler may not use what it knew about `hit`.
        FAKE_VALUE(hit);
        if (hit->m_Dispos.traceHitOff) {
            collision::object::ObjRoot* shape = hit->m_HitShape;
            shape->setCollideMask(shape->m_CollideMask & ~TRACE_WALK_HIT_GROUPS);
        }
    }
    math::Vec3 target(npc->m_TracePoints.back().get_x(), 0.0f, npc->m_TracePoints.back().get_z());
    math::Vec3 pos(handle.get()->m_Position.get_x(), 0.0f, handle.get()->m_Position.get_z());
    math::Vec3 dir = target - pos;
    f32 lengthSq = dir.LengthSquared();
    dir.Normalize();
    if (lengthSq != 0.0f) {
        pos.set_x(pos.get_x() + speed * dir.get_x() * static_cast<Npc*>(handle.HandleBase::get())->m_Owner->m_Clock->m_Frames);
        f32 stepZ = speed * dir.get_z() * static_cast<Npc*>(handle.HandleBase::get())->m_Owner->m_Clock->m_Frames;
        pos.set_z(pos.get_z() + stepZ);
    }
    if (dir.Dot(target - pos) < 0.0f || math::Vec3Static::DistanceSquared(pos, target) < FLT_EPSILON) {
        npc->m_TracePoints.pop_back();
    }
    if (in_prowl_end) {
        // FAKE: operator-> written out: the game tests the continue flag on the object it checked and copies the
        // area from the slot's.
        util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
        Npc* object = static_cast<Npc*>(slot.object);
        Npc* checked = slot.serial == handle.m_Serial ? object : nullptr;
        if (!checked->m_TraceProwlContinue) {
            wld::fld::npc::NpcArea area = object->m_ProwlArea;
            if (wld::fld::npc::IsInsideArea(area, handle.operator->())) {
                npc->m_TracePoints.clear();
            }
        }
    }
    Npc* walker = handle.operator->();
    pos.set_y(walker->m_Position.get_y());
    walker->m_Position = pos;
    Npc* turner = handle.get();
    // FAKE: no code; from here on the compiler may not use what it knew about `turner`.
    FAKE_VALUE(turner);
    turner->m_Dir = math::CalcDir(dir.get_x(), dir.get_z());
    handle.get()->m_NoHitMapSide = true;
    as::Context::current()->wait();
}

/** Whether the NPC is the one whose battle was started. */
static bool IsEnterBattleLeader(NpcHandle handle) {
    as::Context::current()->done();
    wld::fld::npc::Manager* manager = wld::fld::npc::g_Manager;
    Npc* npc = handle.get();
    Npc* leader = manager->m_BattleNpc.get();
    if (leader == nullptr) {
        return false;
    }
    // FAKE: no code; keeps a branch for the missing leader.
    FAKE_VALUE(leader);
    return npc == leader;
}

/** Sets the NPCs that an NPC is afraid of. */
static void SetFearNpcList(NpcHandle handle, const CScriptArray& npc_list) {
    as::Context::current()->done();
    for (u32 i = 0; i < npc_list.GetSize(); i++) {
        Npc* npc = handle.get();
        const as::string* name = static_cast<const as::string*>(npc_list.At(i));
        std::string fear(name->c_str());
        npc->m_FearNpcList.emplace_back(fear);
    }
}

/** Sets the papier-mache models that an NPC is afraid of. */
static void SetFearHarikoList(NpcHandle handle, const CScriptArray& hariko_list) {
    as::Context::current()->done();
    for (u32 i = 0; i < hariko_list.GetSize(); i++) {
        Npc* npc = handle.get();
        const as::string* name = static_cast<const as::string*>(hariko_list.At(i));
        std::string fear(name->c_str());
        npc->m_FearHarikoList.emplace_back(fear);
    }
}

/** The script an NPC runs. */
static as::ScriptHandle GetScript(NpcHandle handle) {
    as::Context::current()->done();
    wld::res::ResScript* res = handle.get()->m_Script.getAs<wld::res::ResScript>();
    return as::ScriptHandle(res->m_Script.get());
}

/** Loads the model files of the NPC kind the record `dispos_id` places. */
static void LoadModel(const as::string& dispos_id) {
    const DisposNpc* record = FindDispos(dispos_id);
    if (record != nullptr) {
        // FAKE: wld::fld::LoadNpcModel written out; the game has its body inlined here.
        const wld::fld::npc::NpcData* npc = wld::fld::data::FindNpcData(record->npcId);
        const wld::fld::data::ModelSet* model = wld::fld::data::FindModelNpc(npc->model);
        if (model != nullptr) {
            for (u32 i = 0; i < model->m_FileCount; i++) {
                const wld::fld::data::ModelFile& file = model->m_Files[i];
                char path[0x80];
                sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
                wld::res::g_ResManager->load<wld::res::ResModel>(path);
                if (file.m_Texture != nullptr) {
                    char texture[0x80];
                    sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, file.m_Texture);
                    wld::res::g_ResManager->load<wld::res::ResTexture>(texture);
                }
                if (npc->texture != nullptr && npc->texture[0] != '\0') {
                    char texture[0x80];
                    sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, npc->texture);
                    wld::res::g_ResManager->load<wld::res::ResTexture>(texture);
                }
            }
        }
    }
    as::Context::current()->done();
}

/** Whether everything asked for is loaded. */
static bool IsLoadedModel() {
    as::Context::current()->done();
    return wld::res::g_ResManager->isLoaded();
}

static as::RegisterGlobalProperty s_ACTION_TALK("npc", "const as_s32 ACTION_TALK", &ACTION_TALK);
static as::RegisterGlobalProperty s_ACTION_SEARCH("npc", "const as_s32 ACTION_SEARCH", &ACTION_SEARCH);
static as::RegisterGlobalProperty s_ACTION_STAMP_TOLERANCE("npc", "const as_s32 ACTION_STAMP_TOLERANCE", &ACTION_STAMP_TOLERANCE);
static as::RegisterGlobalProperty s_ACTION_HAMMER_TOLERANCE("npc", "const as_s32 ACTION_HAMMER_TOLERANCE", &ACTION_HAMMER_TOLERANCE);
static as::RegisterGlobalProperty s_ACTION_MUTEKI_NO_HIT("npc", "const as_s32 ACTION_MUTEKI_NO_HIT", &ACTION_MUTEKI_NO_HIT);
static as::RegisterGlobalProperty s_ACTION_STAR_TOLERANCE("npc", "const as_s32 ACTION_STAR_TOLERANCE", &ACTION_STAR_TOLERANCE);
static as::RegisterGlobalProperty s_ACTION_MUTEKI_FORCE_NOTIFY("npc", "const as_s32 ACTION_MUTEKI_FORCE_NOTIFY", &ACTION_MUTEKI_FORCE_NOTIFY);
static as::RegisterGlobalProperty s_PROWL_TYPE_AREA("npc", "const as_s32 PROWL_TYPE_AREA", &PROWL_TYPE_AREA);
static as::RegisterGlobalProperty s_PROWL_TYPE_LINE("npc", "const as_s32 PROWL_TYPE_LINE", &PROWL_TYPE_LINE);
static as::RegisterGlobalProperty s_PROWL_SHAPE_RECT("npc", "const as_s32 PROWL_SHAPE_RECT", &PROWL_SHAPE_RECT);
static as::RegisterGlobalProperty s_PROWL_SHAPE_CIRCLE("npc", "const as_s32 PROWL_SHAPE_CIRCLE", &PROWL_SHAPE_CIRCLE);
static as::RegisterGlobalProperty s_PROWL_ORDER_RETURN("npc", "const as_s32 PROWL_ORDER_RETURN", &PROWL_ORDER_RETURN);
static as::RegisterGlobalProperty s_PROWL_ORDER_LOOP("npc", "const as_s32 PROWL_ORDER_LOOP", &PROWL_ORDER_LOOP);
static as::RegisterGlobalProperty s_RETURN_POINT_INIT("npc", "const as_s32 RETURN_POINT_INIT", &RETURN_POINT_INIT);
static as::RegisterGlobalProperty s_RETURN_POINT_WATCH("npc", "const as_s32 RETURN_POINT_WATCH", &RETURN_POINT_WATCH);
static as::RegisterGlobalProperty s_ExitReason_None("npc", "const as_s32 ExitReason_None", &ExitReason_None);
static as::RegisterGlobalProperty s_ExitReason_Battle("npc", "const as_s32 ExitReason_Battle", &ExitReason_Battle);
static as::RegisterGlobalProperty s_ExitReason_ParentDead("npc", "const as_s32 ExitReason_ParentDead", &ExitReason_ParentDead);
static as::RegisterGlobalProperty s_ExitReason_FirstAttack("npc", "const as_s32 ExitReason_FirstAttack", &ExitReason_FirstAttack);
static as::RegisterGlobalProperty s_EventStateType_Stop("npc", "const as_s32 EventStateType_Stop", &EventStateType_Stop);
static as::RegisterGlobalProperty s_EventStateType_Pause("npc", "const as_s32 EventStateType_Pause", &EventStateType_Pause);
static as::RegisterGlobalProperty s_EventStateType_Through("npc", "const as_s32 EventStateType_Through", &EventStateType_Through);
static as::RegisterGlobalProperty s_ActionType_Init("npc", "const as_s32 ActionType_Init", &ActionType_Init);
static as::RegisterGlobalProperty s_ActionType_Main("npc", "const as_s32 ActionType_Main", &ActionType_Main);
static as::RegisterGlobalProperty s_ActionType_Entry("npc", "const as_s32 ActionType_Entry", &ActionType_Entry);
static as::RegisterGlobalProperty s_ActionType_Reaction("npc", "const as_s32 ActionType_Reaction", &ActionType_Reaction);
static as::RegisterGlobalProperty s_ActionType_Find("npc", "const as_s32 ActionType_Find", &ActionType_Find);
static as::RegisterGlobalProperty s_ActionType_Lost("npc", "const as_s32 ActionType_Lost", &ActionType_Lost);
static as::RegisterGlobalProperty s_ActionType_Return("npc", "const as_s32 ActionType_Return", &ActionType_Return);
static as::RegisterGlobalProperty s_ActionType_Escaped("npc", "const as_s32 ActionType_Escaped", &ActionType_Escaped);
static as::RegisterGlobalProperty s_ActionType_BattleGuest("npc", "const as_s32 ActionType_BattleGuest", &ActionType_BattleGuest);
static as::RegisterGlobalProperty s_ActionType_Exit("npc", "const as_s32 ActionType_Exit", &ActionType_Exit);
static as::RegisterGlobalProperty s_ActionType_ExitByStar("npc", "const as_s32 ActionType_ExitByStar", &ActionType_ExitByStar);
static as::RegisterGlobalProperty s_ActionType_ExitByFirstAttack("npc", "const as_s32 ActionType_ExitByFirstAttack", &ActionType_ExitByFirstAttack);
static as::RegisterGlobalProperty s_ActionType_ExitByDashAttack("npc", "const as_s32 ActionType_ExitByDashAttack", &ActionType_ExitByDashAttack);
static as::RegisterGlobalProperty s_ActionType_ExitByGimmick("npc", "const as_s32 ActionType_ExitByGimmick", &ActionType_ExitByGimmick);
static as::RegisterGlobalProperty s_ActionType_Draw("npc", "const as_s32 ActionType_Draw", &ActionType_Draw);
static as::RegisterGlobalProperty s_ActionType_Talk("npc", "const as_s32 ActionType_Talk", &ActionType_Talk);
static as::RegisterGlobalProperty s_ActionType_Fall("npc", "const as_s32 ActionType_Fall", &ActionType_Fall);
static as::RegisterGlobalProperty s_ActionType_Damage("npc", "const as_s32 ActionType_Damage", &ActionType_Damage);
static as::RegisterGlobalProperty s_ActionType_Encount("npc", "const as_s32 ActionType_Encount", &ActionType_Encount);
static as::RegisterObjectType s_Type_DisposData("npc", "DisposData", 0x1b0, 0x1f02);
static as::RegisterObjectBehaviour s_DisposData_ConstructDisposData("npc", "DisposData", asFUNCTION(ConstructDisposData), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DisposData_DestructDisposData("npc", "DisposData", asFUNCTION(DestructDisposData), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectProperty s_DisposData_m_pos("npc", "DisposData", "math::Vec3 m_pos", 0x48);
static as::RegisterObjectProperty s_DisposData_m_rot("npc", "DisposData", "f32 m_rot", 0x54);
static as::RegisterObjectProperty s_DisposData_m_invisible("npc", "DisposData", "bool m_invisible", 0x58);
static as::RegisterObjectProperty s_DisposData_m_enemy("npc", "DisposData", "bool m_enemy", 0x59);
static as::RegisterObjectProperty s_DisposData_m_viewAngle("npc", "DisposData", "f32 m_viewAngle", 0x98);
static as::RegisterObjectProperty s_DisposData_m_viewDist("npc", "DisposData", "f32 m_viewDist", 0x9c);
static as::RegisterObjectMethod s_DisposData_get_m_name("npc", "DisposData", asFUNCTION(get_m_name), "string get_m_name() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_npc_Id("npc", "DisposData", asFUNCTION(get_m_npc_Id), "string get_m_npc_Id() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_btlSetId("npc", "DisposData", asFUNCTION(get_m_btlSetId), "string get_m_btlSetId() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_INIT("npc", "DisposData", asFUNCTION(get_m_func_INIT), "string get_m_func_INIT() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_ENTRY("npc", "DisposData", asFUNCTION(get_m_func_ENTRY), "string get_m_func_ENTRY() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_MAIN("npc", "DisposData", asFUNCTION(get_m_func_MAIN), "string get_m_func_MAIN() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_TALK("npc", "DisposData", asFUNCTION(get_m_func_TALK), "string get_m_func_TALK() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_ACTION("npc", "DisposData", asFUNCTION(get_m_func_ACTION), "string get_m_func_ACTION() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_EXIT("npc", "DisposData", asFUNCTION(get_m_func_EXIT), "string get_m_func_EXIT() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_get_m_func_ESCAPE("npc", "DisposData", asFUNCTION(get_m_func_ESCAPE), "string get_m_func_ESCAPE() const property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_name("npc", "DisposData", asFUNCTION(set_m_name), "void set_m_name(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_npc_Id("npc", "DisposData", asFUNCTION(set_m_npc_Id), "void set_m_npc_Id(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_btlSetId("npc", "DisposData", asFUNCTION(set_m_btlSetId), "void set_m_btlSetId(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_INIT("npc", "DisposData", asFUNCTION(set_m_func_INIT), "void set_m_func_INIT(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_ENTRY("npc", "DisposData", asFUNCTION(set_m_func_ENTRY), "void set_m_func_ENTRY(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_MAIN("npc", "DisposData", asFUNCTION(set_m_func_MAIN), "void set_m_func_MAIN(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_TALK("npc", "DisposData", asFUNCTION(set_m_func_TALK), "void set_m_func_TALK(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_ACTION("npc", "DisposData", asFUNCTION(set_m_func_ACTION), "void set_m_func_ACTION(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_EXIT("npc", "DisposData", asFUNCTION(set_m_func_EXIT), "void set_m_func_EXIT(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DisposData_set_m_func_ESCAPE("npc", "DisposData", asFUNCTION(set_m_func_ESCAPE), "void set_m_func_ESCAPE(string&) property", asCALL_CDECL_OBJLAST);
static as::RegisterGlobalFunction s_Show("npc", asFUNCTION(Show), "void Show(Handle handle)");
static as::RegisterGlobalFunction s_Hide("npc", asFUNCTION(Hide), "void Hide(Handle handle)");
static as::RegisterGlobalFunction s_SetAlive("npc", asFUNCTION(SetAlive), "void SetAlive(Handle handle)");
static as::RegisterGlobalFunction s_IsAlive("npc", asFUNCTION(IsAlive), "bool IsAlive(Handle handle)");
static as::RegisterGlobalFunction s_IsAliveNoDefeat("npc", asFUNCTION(IsAliveNoDefeat), "bool IsAliveNoDefeat(Handle handle)");
static as::RegisterGlobalFunction s_SetDefeat("npc", asFUNCTION(SetDefeat), "void SetDefeat(Handle handle)");
static as::RegisterGlobalFunction s_IsDefeated("npc", asFUNCTION(IsDefeated), "bool IsDefeated(Handle handle)");
static as::RegisterGlobalFunction s_RunMain("npc", asFUNCTION(RunMain), "void RunMain(Handle handle)");
static as::RegisterGlobalFunction s_SwitchAction("npc", asFUNCTION(SwitchAction), "void SwitchAction(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchMain("npc", asFUNCTION(SwitchMain), "void SwitchMain(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchMainNoExecute("npc", asFUNCTION(SwitchMainNoExecute), "void SwitchMainNoExecute(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchFind("npc", asFUNCTION(SwitchFind), "void SwitchFind(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchLost("npc", asFUNCTION(SwitchLost), "void SwitchLost(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchReturn("npc", asFUNCTION(SwitchReturn), "void SwitchReturn(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchEscaped("npc", asFUNCTION(SwitchEscaped), "void SwitchEscaped(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchEncount("npc", asFUNCTION(SwitchEncount), "void SwitchEncount(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchExit("npc", asFUNCTION(SwitchExit), "void SwitchExit(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchExitByStar("npc", asFUNCTION(SwitchExitByStar), "void SwitchExitByStar(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchExitByFirstAttack("npc", asFUNCTION(SwitchExitByFirstAttack), "void SwitchExitByFirstAttack(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchExitByDashAttack("npc", asFUNCTION(SwitchExitByDashAttack), "void SwitchExitByDashAttack(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchExitByGimmick("npc", asFUNCTION(SwitchExitByGimmick), "void SwitchExitByGimmick(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_SwitchTalk("npc", asFUNCTION(SwitchTalk), "void SwitchTalk(Handle handle, const string& func_name)");
static as::RegisterGlobalFunction s_ResetSwitch("npc", asFUNCTIONPR(ResetSwitch, (NpcHandle), void), "void ResetSwitch(Handle handle)");
static as::RegisterGlobalFunction s_ResetSwitch2("npc", asFUNCTIONPR(ResetSwitch, (NpcHandle, s32), void), "void ResetSwitch(Handle handle, int action_type)");
static as::RegisterGlobalFunction s_SwitchAll("npc", asFUNCTIONPR(SwitchAll, (NpcHandle), void), "void SwitchAll(Handle handle)");
static as::RegisterGlobalFunction s_SwitchAll2("npc", asFUNCTIONPR(SwitchAll, (NpcHandle, const as::string&), void), "void SwitchAll(Handle handle, const string& name_space)");
static as::RegisterGlobalFunction s_LockState("npc", asFUNCTION(LockState), "void LockState(Handle handle)");
static as::RegisterGlobalFunction s_UnlockState("npc", asFUNCTION(UnlockState), "void UnlockState(Handle handle)");
static as::RegisterGlobalFunction s_SetActionFlag("npc", asFUNCTION(SetActionFlag), "void SetActionFlag(Handle handle, bool set, int flg)");
static as::RegisterGlobalFunction s_CheckActionFlag("npc", asFUNCTION(CheckActionFlag), "bool CheckActionFlag(Handle handle, int flg)");
static as::RegisterGlobalFunction s_GetAttackPower("npc", asFUNCTION(GetAttackPower), "int GetAttackPower(Handle handle)");
static as::RegisterGlobalFunction s_IsEnemy("npc", asFUNCTION(IsEnemy), "bool IsEnemy(Handle handle)");
static as::RegisterGlobalFunction s_IsEnemyItem("npc", asFUNCTION(IsEnemyItem), "bool IsEnemyItem(Handle handle)");
static as::RegisterGlobalFunction s_SetEnemyItem("npc", asFUNCTION(SetEnemyItem), "void SetEnemyItem(Handle handle, bool set)");
static as::RegisterGlobalFunction s_Undead("npc", asFUNCTION(Undead), "void Undead(Handle handle)");
static as::RegisterGlobalFunction s_UndeadOff("npc", asFUNCTION(UndeadOff), "void UndeadOff(Handle handle)");
static as::RegisterGlobalFunction s_SetDeleteOnEscaped("npc", asFUNCTION(SetDeleteOnEscaped), "void SetDeleteOnEscaped(Handle handle, bool is_delete)");
static as::RegisterGlobalFunction s_SetDeleteOnDefeat("npc", asFUNCTION(SetDeleteOnDefeat), "void SetDeleteOnDefeat(Handle handle, bool is_delete)");
static as::RegisterGlobalFunction s_SetStumpSE("npc", asFUNCTION(SetStumpSE), "void SetStumpSE(Handle handle, string stump_se)");
static as::RegisterGlobalFunction s_SeparateHammerHit("npc", asFUNCTION(SeparateHammerHit), "void SeparateHammerHit(Handle handle, bool enable=true)");
static as::RegisterGlobalFunction s_GetHammerHitSize("npc", asFUNCTION(GetHammerHitSize), "math::Vec3 GetHammerHitSize(Handle handle)");
static as::RegisterGlobalFunction s_SetHammerHitSize("npc", asFUNCTION(SetHammerHitSize), "void SetHammerHitSize(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_GetHammerHitOffsetPos("npc", asFUNCTION(GetHammerHitOffsetPos), "math::Vec3 GetHammerHitOffsetPos(Handle handle)");
static as::RegisterGlobalFunction s_SetHammerHitOffsetPos("npc", asFUNCTION(SetHammerHitOffsetPos), "void SetHammerHitOffsetPos(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetSwingHammerHit("npc", asFUNCTION(SetSwingHammerHit), "void SetSwingHammerHit(Handle handle, bool enable=true)");
static as::RegisterGlobalFunction s_SetEnableCollision_Fly("npc", asFUNCTION(SetEnableCollision_Fly), "void SetEnableCollision_Fly(Handle handle)");
static as::RegisterGlobalFunction s_SetEnableCollision_FlyWeapon("npc", asFUNCTION(SetEnableCollision_FlyWeapon), "void SetEnableCollision_FlyWeapon(Handle handle)");
static as::RegisterGlobalFunction s_SetEnableCollision_BoundWeapon("npc", asFUNCTION(SetEnableCollision_BoundWeapon), "void SetEnableCollision_BoundWeapon(Handle handle)");
static as::RegisterGlobalFunction s_DisableFind("npc", asFUNCTION(DisableFind), "void DisableFind(Handle handle)");
static as::RegisterGlobalFunction s_EnableFind("npc", asFUNCTION(EnableFind), "void EnableFind(Handle handle)");
static as::RegisterGlobalFunction s_PauseFind("npc", asFUNCTION(PauseFind), "void PauseFind(Handle handle)");
static as::RegisterGlobalFunction s_ResumePauseFind("npc", asFUNCTION(ResumePauseFind), "void ResumePauseFind(Handle handle)");
static as::RegisterGlobalFunction s_DisableVehicleHornFind("npc", asFUNCTION(DisableVehicleHornFind), "void DisableVehicleHornFind(Handle handle)");
static as::RegisterGlobalFunction s_EnableVehicleHornFind("npc", asFUNCTION(EnableVehicleHornFind), "void EnableVehicleHornFind(Handle handle)");
static as::RegisterGlobalFunction s_DisableAreaEncount("npc", asFUNCTION(DisableAreaEncount), "void DisableAreaEncount(Handle handle)");
static as::RegisterGlobalFunction s_EnableAreaEncount("npc", asFUNCTION(EnableAreaEncount), "void EnableAreaEncount(Handle handle)");
static as::RegisterGlobalFunction s_DisableBlcok("npc", asFUNCTION(DisableBlcok), "void DisableBlcok(Handle handle)");
static as::RegisterGlobalFunction s_EnableBlock("npc", asFUNCTION(EnableBlock), "void EnableBlock(Handle handle)");
static as::RegisterGlobalFunction s_SetProwlType("npc", asFUNCTION(SetProwlType), "void SetProwlType(Handle handle, int type)");
static as::RegisterGlobalFunction s_DisableProwl("npc", asFUNCTION(DisableProwl), "void DisableProwl(Handle handle)");
static as::RegisterGlobalFunction s_EnableProwl("npc", asFUNCTION(EnableProwl), "void EnableProwl(Handle handle)");
static as::RegisterGlobalFunction s_EnableFloating("npc", asFUNCTION(EnableFloating), "void EnableFloating(Handle handle)");
static as::RegisterGlobalFunction s_DisableFloating("npc", asFUNCTION(DisableFloating), "void DisableFloating(Handle handle)");
static as::RegisterGlobalFunction s_InitFloating("npc", asFUNCTION(InitFloating), "void InitFloating(Handle handle)");
static as::RegisterGlobalFunction s_IsFloating("npc", asFUNCTION(IsFloating), "bool IsFloating(Handle handle)");
static as::RegisterGlobalFunction s_SetFloorOffset("npc", asFUNCTION(SetFloorOffset), "void SetFloorOffset(Handle handle, f32 floor_offset)");
static as::RegisterGlobalFunction s_GetFloorOffset("npc", asFUNCTION(GetFloorOffset), "f32 GetFloorOffset(Handle handle)");
static as::RegisterGlobalFunction s_FixDirOnTalk("npc", asFUNCTION(FixDirOnTalk), "void FixDirOnTalk(Handle handle)");
static as::RegisterGlobalFunction s_SetAnimeOnTalk("npc", asFUNCTION(SetAnimeOnTalk), "void SetAnimeOnTalk(Handle handle, const string& anime)");
static as::RegisterGlobalFunction s_UnfixDirOnTalk("npc", asFUNCTION(UnfixDirOnTalk), "void UnfixDirOnTalk(Handle handle)");
static as::RegisterGlobalFunction s_PauseMainByTalkable("npc", asFUNCTION(PauseMainByTalkable), "void PauseMainByTalkable(Handle handle)");
static as::RegisterGlobalFunction s_UnpauseMainByTalkable("npc", asFUNCTION(UnpauseMainByTalkable), "void UnpauseMainByTalkable(Handle handle)");
static as::RegisterGlobalFunction s_SetNoAttentionTalking("npc", asFUNCTION(SetNoAttentionTalking), "void SetNoAttentionTalking(Handle handle, bool no_attention)");
static as::RegisterGlobalFunction s_EnableReturn("npc", asFUNCTION(EnableReturn), "void EnableReturn(Handle handle)");
static as::RegisterGlobalFunction s_DisableReturn("npc", asFUNCTION(DisableReturn), "void DisableReturn(Handle handle)");
static as::RegisterGlobalFunction s_ForceReturn("npc", asFUNCTION(ForceReturn), "void ForceReturn(Handle handle)");
static as::RegisterGlobalFunction s_IsFoundReturn("npc", asFUNCTION(IsFoundReturn), "bool IsFoundReturn(Handle handle)");
static as::RegisterGlobalFunction s_GetWalkMoveSpeed("npc", asFUNCTION(GetWalkMoveSpeed), "f32 GetWalkMoveSpeed(Handle handle)");
static as::RegisterGlobalFunction s_SetWalkMoveSpeed("npc", asFUNCTION(SetWalkMoveSpeed), "void SetWalkMoveSpeed(Handle handle, f32 speed)");
static as::RegisterGlobalFunction s_GetChaseMoveSpeed("npc", asFUNCTION(GetChaseMoveSpeed), "f32 GetChaseMoveSpeed(Handle handle)");
static as::RegisterGlobalFunction s_SetChaseMoveSpeed("npc", asFUNCTION(SetChaseMoveSpeed), "void SetChaseMoveSpeed(Handle handle, f32 speed)");
static as::RegisterGlobalFunction s_SetMoveSpeedToWalk("npc", asFUNCTION(SetMoveSpeedToWalk), "void SetMoveSpeedToWalk(Handle handle)");
static as::RegisterGlobalFunction s_SetMoveSpeedToChase("npc", asFUNCTION(SetMoveSpeedToChase), "void SetMoveSpeedToChase(Handle handle)");
static as::RegisterGlobalFunction s_SetChaseSpeed("npc", asFUNCTION(SetChaseSpeed), "void SetChaseSpeed(Handle handle, f32 speed)");
static as::RegisterGlobalFunction s_ResetChaseSpeed("npc", asFUNCTION(ResetChaseSpeed), "void ResetChaseSpeed(Handle handle)");
static as::RegisterGlobalFunction s_RotToDispos("npc", asFUNCTION(RotToDispos), "void RotToDispos(Handle handle)");
static as::RegisterGlobalFunction s_IsPreEntry("npc", asFUNCTION(IsPreEntry), "bool IsPreEntry(Handle handle)");
static as::RegisterGlobalFunction s_ForceRunPreEntry("npc", asFUNCTION(ForceRunPreEntry), "void ForceRunPreEntry(Handle handle)");
static as::RegisterGlobalFunction s_ClearPreEntry("npc", asFUNCTION(ClearPreEntry), "void ClearPreEntry(Handle handle)");
static as::RegisterGlobalFunction s_SetPreEntry("npc", asFUNCTION(SetPreEntry), "void SetPreEntry(Handle handle)");
static as::RegisterGlobalFunction s_GetPreEntryPos("npc", asFUNCTION(GetPreEntryPos), "const math::Vec3& GetPreEntryPos(Handle handle)");
static as::RegisterGlobalFunction s_GetPreEntryDir("npc", asFUNCTION(GetPreEntryDir), "f32 GetPreEntryDir(Handle handle)");
static as::RegisterGlobalFunction s_GetOriginalPos("npc", asFUNCTIONPR(GetOriginalPos, (NpcHandle), const math::Vec3&), "const math::Vec3& GetOriginalPos(Handle handle)");
static as::RegisterGlobalFunction s_GetOriginalPos2("npc", asFUNCTIONPR(GetOriginalPos, (NpcHandle, math::Vec3&), void), "void GetOriginalPos(Handle handle, math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetOriginalPos3("npc", asFUNCTIONPR(GetOriginalPos, (NpcHandle, f32&, f32&, f32&), void), "void GetOriginalPos(Handle handle, f32& x, f32& y, f32& z)");
static as::RegisterGlobalFunction s_GetOriginalPosXZ("npc", asFUNCTION(GetOriginalPosXZ), "void GetOriginalPosXZ(Handle handle, f32& x, f32& z)");
static as::RegisterGlobalFunction s_SetOriginalPos("npc", asFUNCTION(SetOriginalPos), "void SetOriginalPos(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetOriginalDir("npc", asFUNCTION(GetOriginalDir), "f32 GetOriginalDir(Handle handle)");
static as::RegisterGlobalFunction s_SetOriginalDir("npc", asFUNCTION(SetOriginalDir), "void SetOriginalDir(Handle handle, f32 dir)");
static as::RegisterGlobalFunction s_CheckOutsideTrace("npc", asFUNCTION(CheckOutsideTrace), "bool CheckOutsideTrace(Handle handle)");
static as::RegisterGlobalFunction s_IsViewLine("npc", asFUNCTION(IsViewLine), "bool IsViewLine(Handle handle)");
static as::RegisterGlobalFunction s_GetViewParam("npc", asFUNCTION(GetViewParam), "void GetViewParam(Handle handle, f32& angle, f32& dist)");
static as::RegisterGlobalFunction s_GetProwlParam("npc", asFUNCTION(GetProwlParam), "void GetProwlParam(Handle handle, math::Vec3& center, math::Vec3& size, f32& rot)");
static as::RegisterGlobalFunction s_GetTraceParam("npc", asFUNCTION(GetTraceParam), "void GetTraceParam(Handle handle, math::Vec3& center, math::Vec3& size, f32& rot)");
static as::RegisterGlobalFunction s_GetTraceActionType("npc", asFUNCTION(GetTraceActionType), "string GetTraceActionType(Handle handle)");
static as::RegisterGlobalFunction s_SetViewParam("npc", asFUNCTION(SetViewParam), "void SetViewParam(Handle handle, f32 angle, f32 dist)");
static as::RegisterGlobalFunction s_SetViewParamEx("npc", asFUNCTION(SetViewParamEx), "void SetViewParamEx(Handle handle, f32 angle, f32 dist, bool useDir)");
static as::RegisterGlobalFunction s_SetProwlParam("npc", asFUNCTION(SetProwlParam), "void SetProwlParam(Handle handle, math::Vec3 center, math::Vec3 size, f32 rot = 0.0f)");
static as::RegisterGlobalFunction s_SetTraceParam("npc", asFUNCTION(SetTraceParam), "void SetTraceParam(Handle handle, math::Vec3 center, math::Vec3 size, f32 rot = 0.0f)");
static as::RegisterGlobalFunction s_ResetViewParam("npc", asFUNCTION(ResetViewParam), "void ResetViewParam(Handle handle)");
static as::RegisterGlobalFunction s_ResetProwlParam("npc", asFUNCTION(ResetProwlParam), "void ResetProwlParam(Handle handle)");
static as::RegisterGlobalFunction s_ResetTraceParam("npc", asFUNCTION(ResetTraceParam), "void ResetTraceParam(Handle handle)");
static as::RegisterGlobalFunction s_DisableTalk("npc", asFUNCTION(DisableTalk), "void DisableTalk(Handle handle)");
static as::RegisterGlobalFunction s_EnableTalk("npc", asFUNCTION(EnableTalk), "void EnableTalk(Handle handle)");
static as::RegisterGlobalFunction s_EnableRangeAction("npc", asFUNCTION(EnableRangeAction), "void EnableRangeAction(Handle handle)");
static as::RegisterGlobalFunction s_DisableRangeAction("npc", asFUNCTION(DisableRangeAction), "void DisableRangeAction(Handle handle)");
static as::RegisterGlobalFunction s_SetRangeActionFunc("npc", asFUNCTION(SetRangeActionFunc), "void SetRangeActionFunc(Handle handle, string enter_func, string leave_func)");
static as::RegisterGlobalFunction s_DisableFreeFall("npc", asFUNCTION(DisableFreeFall), "void DisableFreeFall(Handle handle)");
static as::RegisterGlobalFunction s_EnableFreeFall("npc", asFUNCTION(EnableFreeFall), "void EnableFreeFall(Handle handle)");
static as::RegisterGlobalFunction s_GetFieldExitItemSet("npc", asFUNCTION(GetFieldExitItemSet), "string GetFieldExitItemSet(Handle handle)");
static as::RegisterGlobalFunction s_Entry("npc", asFUNCTIONPR(Entry, (as::string&, bool), NpcHandle), "Handle Entry(string& dispos_id, bool force_invisible)");
static as::RegisterGlobalFunction s_Entry2("npc", asFUNCTIONPR(Entry, (as::string&, bool, const math::Vec3&), NpcHandle), "Handle Entry(string& dispos_id, bool force_invisible, const math::Vec3& force_pos)");
static as::RegisterGlobalFunction s_Entry3("npc", asFUNCTIONPR(Entry, (as::string&, bool, const math::Vec3&, f32), NpcHandle), "Handle Entry(string& dispos_id, bool force_invisible, const math::Vec3& force_pos, f32 force_dir)");
static as::RegisterGlobalFunction s_EntryGenerate("npc", asFUNCTIONPR(EntryGenerate, (DisposData&), NpcHandle), "Handle EntryGenerate(DisposData& dispos)");
static as::RegisterGlobalFunction s_EntryGenerate2("npc", asFUNCTIONPR(EntryGenerate, (DisposData&, const math::Vec3&), NpcHandle), "Handle EntryGenerate(DisposData& dispos, const math::Vec3& force_pos)");
static as::RegisterGlobalFunction s_EntryGenerate3("npc", asFUNCTIONPR(EntryGenerate, (DisposData&, const math::Vec3&, f32), NpcHandle), "Handle EntryGenerate(DisposData& dispos, const math::Vec3& force_pos, f32 force_dir)");
static as::RegisterGlobalFunction s_EntryChild("npc", asFUNCTION(EntryChild), "Handle EntryChild(const string& id, const string& name, Handle parent)");
static as::RegisterGlobalFunction s_EntryNoChild("npc", asFUNCTION(EntryNoChild), "Handle EntryNoChild(const string& id, const string& name, Handle parent)");
static as::RegisterGlobalFunction s_IsAdditionalEntry("npc", asFUNCTION(IsAdditionalEntry), "bool IsAdditionalEntry(Handle handle)");
static as::RegisterGlobalFunction s_WaitIsReady("npc", asFUNCTION(WaitIsReady), "void WaitIsReady(Handle handle)");
static as::RegisterGlobalFunction s_Delete("npc", asFUNCTION(Delete), "void Delete(Handle handle, bool direct=false)");
static as::RegisterGlobalFunction s_ExitChild("npc", asFUNCTION(ExitChild), "void ExitChild(Handle handle)");
static as::RegisterGlobalFunction s_IsChild("npc", asFUNCTION(IsChild), "bool IsChild(Handle handle)");
static as::RegisterGlobalFunction s_GetParent("npc", asFUNCTION(GetParent), "Handle GetParent(Handle handle)");
static as::RegisterGlobalFunction s_ResetRotNecessary("npc", asFUNCTION(ResetRotNecessary), "void ResetRotNecessary(Handle handle)");
static as::RegisterGlobalFunction s_ForceFind("npc", asFUNCTION(ForceFind), "void ForceFind(Handle handle)");
static as::RegisterGlobalFunction s_AutoFind("npc", asFUNCTION(AutoFind), "void AutoFind(Handle handle)");
static as::RegisterGlobalFunction s_IsStatusFind("npc", asFUNCTION(IsStatusFind), "bool IsStatusFind(Handle handle)");
static as::RegisterGlobalFunction s_IsCanceledFind("npc", asFUNCTION(IsCanceledFind), "bool IsCanceledFind(Handle handle)");
static as::RegisterGlobalFunction s_BeginEvent("npc", asFUNCTION(BeginEvent), "void BeginEvent (Handle handle, int event_state_type=EventStateType_Pause)");
static as::RegisterGlobalFunction s_EndEvent("npc", asFUNCTION(EndEvent), "void EndEvent(Handle handle)");
static as::RegisterGlobalFunction s_IsRunningAction("npc", asFUNCTION(IsRunningAction), "bool IsRunningAction(Handle handle)");
static as::RegisterGlobalFunction s_IsPausedAction("npc", asFUNCTION(IsPausedAction), "bool IsPausedAction(Handle handle)");
static as::RegisterGlobalFunction s_IsRunningMain("npc", asFUNCTION(IsRunningMain), "bool IsRunningMain(Handle handle)");
static as::RegisterGlobalFunction s_IsPausedMain("npc", asFUNCTION(IsPausedMain), "bool IsPausedMain(Handle handle)");
static as::RegisterGlobalFunction s_GetExitReason("npc", asFUNCTION(GetExitReason), "int GetExitReason(Handle handle)");
static as::RegisterGlobalFunction s_ChangeStateExit("npc", asFUNCTION(ChangeStateExit), "void ChangeStateExit(Handle handle, int reason=ExitReason_Battle)");
static as::RegisterGlobalFunction s_ChangeStateLost("npc", asFUNCTION(ChangeStateLost), "void ChangeStateLost(Handle handle)");
static as::RegisterGlobalFunction s_ChangeStateEventWait("npc", asFUNCTION(ChangeStateEventWait), "void ChangeStateEventWait(Handle handle, bool manual_mode = false)");
static as::RegisterGlobalFunction s_ChangeStateEventWaitAll("npc", asFUNCTION(ChangeStateEventWaitAll), "void ChangeStateEventWaitAll(bool manual_mode = false)");
static as::RegisterGlobalFunction s_ChangeStateReactionWind("npc", asFUNCTION(ChangeStateReactionWind), "void ChangeStateReactionWind(Handle handle)");
static as::RegisterGlobalFunction s_SetDisableEventWait("npc", asFUNCTION(SetDisableEventWait), "void SetDisableEventWait(Handle handle, bool disable)");
static as::RegisterGlobalFunction s_SetCheckToHitMap("npc", asFUNCTION(SetCheckToHitMap), "void SetCheckToHitMap(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapLower("npc", asFUNCTION(SetCheckToHitMapLower), "void SetCheckToHitMapLower(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapUpper("npc", asFUNCTION(SetCheckToHitMapUpper), "void SetCheckToHitMapUpper(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapSide("npc", asFUNCTION(SetCheckToHitMapSide), "void SetCheckToHitMapSide(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_setCheckMapLowerPosHigh("npc", asFUNCTION(setCheckMapLowerPosHigh), "void setCheckMapLowerPosHigh(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetHitShapeNoPushForPlayer("npc", asFUNCTION(SetHitShapeNoPushForPlayer), "void SetHitShapeNoPushForPlayer( Handle handle )");
static as::RegisterGlobalFunction s_ClearActionPrev("npc", asFUNCTION(ClearActionPrev), "void ClearActionPrev(Handle handle)");
static as::RegisterGlobalFunction s_PushActionPrev("npc", asFUNCTION(PushActionPrev), "void PushActionPrev(Handle handle)");
static as::RegisterGlobalFunction s_PushActionFirst("npc", asFUNCTION(PushActionFirst), "void PushActionFirst(Handle handle)");
static as::RegisterGlobalFunction s_PopActionPrev("npc", asFUNCTION(PopActionPrev), "void PopActionPrev(Handle handle, bool state = true, bool anime = true, bool dir = true, bool prev_clear = true)");
static as::RegisterGlobalFunction s_PeriodActionPrevAnim("npc", asFUNCTIONPR(PeriodActionPrevAnim, (NpcHandle), void), "void PeriodActionPrevAnim(Handle handle)");
static as::RegisterGlobalFunction s_PeriodActionPrevAnim2("npc", asFUNCTIONPR(PeriodActionPrevAnim, (NpcHandle, const as::string&), void), "void PeriodActionPrevAnim(Handle handle, const string& except)");
static as::RegisterGlobalFunction s_EnableEncountAnim("npc", asFUNCTION(EnableEncountAnim), "void EnableEncountAnim(Handle handle)");
static as::RegisterGlobalFunction s_DisableEncountAnim("npc", asFUNCTION(DisableEncountAnim), "void DisableEncountAnim(Handle handle)");
static as::RegisterGlobalFunction s_PlayEncountAnim("npc", asFUNCTION(PlayEncountAnim), "void PlayEncountAnim(Handle handle)");
static as::RegisterGlobalFunction s_GetDamageAnim("npc", asFUNCTION(GetDamageAnim), "string GetDamageAnim(Handle handle)");
static as::RegisterGlobalFunction s_SetDamageAnim("npc", asFUNCTION(SetDamageAnim), "void SetDamageAnim(Handle handle, string damage_anim)");
static as::RegisterGlobalFunction s_EntryDefeatedEffect("npc", asFUNCTION(EntryDefeatedEffect), "void EntryDefeatedEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsNoProwl("npc", asFUNCTION(IsNoProwl), "bool IsNoProwl(Handle handle)");
static as::RegisterGlobalFunction s_SetProwlInterval("npc", asFUNCTION(SetProwlInterval), "void SetProwlInterval(Handle handle, f32 interval)");
static as::RegisterGlobalFunction s_GetProwlInterval("npc", asFUNCTION(GetProwlInterval), "f32 GetProwlInterval(Handle handle)");
static as::RegisterGlobalFunction s_GetProwlIntervalWithRandom("npc", asFUNCTION(GetProwlIntervalWithRandom), "f32 GetProwlIntervalWithRandom(Handle handle)");
static as::RegisterGlobalFunction s_SetProwlAreaPos("npc", asFUNCTION(SetProwlAreaPos), "void SetProwlAreaPos(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_GetProwlOrder("npc", asFUNCTION(GetProwlOrder), "int GetProwlOrder(Handle handle)");
static as::RegisterGlobalFunction s_GetProwlPointCount("npc", asFUNCTION(GetProwlPointCount), "int GetProwlPointCount(Handle handle)");
static as::RegisterGlobalFunction s_GetProwlPoint("npc", asFUNCTION(GetProwlPoint), "math::Vec3 GetProwlPoint(Handle handle, int idx)");
static as::RegisterGlobalFunction s_AutoProwl("npc", asFUNCTION(AutoProwl), "void AutoProwl(Handle handle)");
static as::RegisterGlobalFunction s_GetProwlPos("npc", asFUNCTION(GetProwlPos), "math::Vec3 GetProwlPos(Handle handle)");
static as::RegisterGlobalFunction s_SetProwlOrder("npc", asFUNCTION(SetProwlOrder), "void SetProwlOrder(Handle handle, int index)");
static as::RegisterGlobalFunction s_IsOutsideProwl("npc", asFUNCTION(IsOutsideProwl), "bool IsOutsideProwl(Handle handle)");
static as::RegisterGlobalFunction s_IsOutsideTrace("npc", asFUNCTION(IsOutsideTrace), "bool IsOutsideTrace(Handle handle)");
static as::RegisterGlobalFunction s_StartTraceRecord("npc", asFUNCTION(StartTraceRecord), "void StartTraceRecord(Handle handle)");
static as::RegisterGlobalFunction s_EndTraceRecord("npc", asFUNCTION(EndTraceRecord), "void EndTraceRecord(Handle handle)");
static as::RegisterGlobalFunction s_SetTraceProwlEnd("npc", asFUNCTION(SetTraceProwlEnd), "void SetTraceProwlEnd(Handle handle, bool in_prowl_end)");
static as::RegisterGlobalFunction s_ReturnTraceWalk("npc", asFUNCTION(ReturnTraceWalk), "void ReturnTraceWalk(Handle handle, bool in_prowl_end = true)");
static as::RegisterGlobalFunction s_SetTalkableIconOffset("npc", asFUNCTION(SetTalkableIconOffset), "void SetTalkableIconOffset(Handle handle, math::Vec3 offset)");
static as::RegisterGlobalFunction s_IsEnterBattleLeader("npc", asFUNCTION(IsEnterBattleLeader), "bool IsEnterBattleLeader(Handle handle)");
static as::RegisterGlobalFunction s_GetBattleSetID("npc", asFUNCTION(GetBattleSetID), "string GetBattleSetID(Handle handle)");
static as::RegisterGlobalFunction s_SetBattleSetID("npc", asFUNCTION(SetBattleSetID), "void SetBattleSetID(Handle handle, const string& battle_set_id)");
static as::RegisterGlobalFunction s_SetBattleSetID_Direct("npc", asFUNCTION(SetBattleSetID_Direct), "void SetBattleSetID_Direct(Handle handle, const string& battle_set_id)");
static as::RegisterGlobalFunction s_SetFearNpcList("npc", asFUNCTION(SetFearNpcList), "void SetFearNpcList(Handle handle, const array<string>& npc_list)");
static as::RegisterGlobalFunction s_SetFearHarikoList("npc", asFUNCTION(SetFearHarikoList), "void SetFearHarikoList(Handle handle, const array<string>& hariko_list)");
static as::RegisterGlobalFunction s_GetEncountPattern("npc", asFUNCTION(GetEncountPattern), "string GetEncountPattern(Handle handle)");
static as::RegisterGlobalFunction s_SetPeraLUT("npc", asFUNCTION(SetPeraLUT), "void SetPeraLUT(Handle handle, const string& set_lut)");
static as::RegisterGlobalFunction s_GetScript("npc", asFUNCTION(GetScript), "as::ScriptHandle GetScript(Handle handle)");
static as::RegisterGlobalFunction s_SetReactionFlg("npc", asFUNCTION(SetReactionFlg), "void SetReactionFlg(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_SetUrouroMoving("npc", asFUNCTION(SetUrouroMoving), "void SetUrouroMoving(Handle handle, bool flg)");
static as::RegisterGlobalFunction s_IsUrouroMoving("npc", asFUNCTION(IsUrouroMoving), "bool IsUrouroMoving(Handle handle)");
static as::RegisterGlobalFunction s_GetStampSE("npc", asFUNCTION(GetStampSE), "string GetStampSE(Handle handle)");
static as::RegisterGlobalFunction s_GetHammerSE("npc", asFUNCTION(GetHammerSE), "string GetHammerSE(Handle handle)");
static as::RegisterGlobalFunction s_GetDeadSE("npc", asFUNCTION(GetDeadSE), "string GetDeadSE(Handle handle)");
static as::RegisterGlobalFunction s_GetTogeSE("npc", asFUNCTION(GetTogeSE), "string GetTogeSE(Handle handle)");
static as::RegisterGlobalFunction s_LoadModel("npc", asFUNCTION(LoadModel), "void LoadModel(const string& dispos_id)");
static as::RegisterGlobalFunction s_IsLoadedModel("npc", asFUNCTION(IsLoadedModel), "bool IsLoadedModel()");
