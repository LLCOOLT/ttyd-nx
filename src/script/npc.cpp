// The script namespace `npc`: field NPCs and enemies (their setup records, state, actions,
// prowling and view).

#include <new>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/script.h"
#include "as/string.h"
#include "math/random.h"
#include "math/vector.h"
#include "sys/system.h"
#include "wld/fld/npc/dispos_data.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/manager.h"

using wld::fld::npc::DisposData;
using wld::fld::npc::Npc;
using wld::fld::npc::NpcHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// Script constants (registered by address).
static const s32 ACTION_TALK = 1;
static const s32 ACTION_SEARCH = 2;
static const s32 ACTION_STAMP_TOLERANCE = 4;
static const s32 ACTION_HAMMER_TOLERANCE = 8;
static const s32 ACTION_MUTEKI_NO_HIT = 16;
static const s32 ACTION_STAR_TOLERANCE = 32;
static const s32 ACTION_MUTEKI_FORCE_NOTIFY = 64;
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

static void ConstructDisposData(DisposData* self) {
    new (self) DisposData();
}

static void DestructDisposData(DisposData* self) {
    self->~DisposData();
}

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

static void Show(NpcHandle handle) {
    as::Context::current()->done();
    handle->show();
}

static void Hide(NpcHandle handle) {
    as::Context::current()->done();
    handle->hide();
}

static void SetDefeat(NpcHandle handle) {
    as::Context::current()->done();
    handle.get()->m_StateManager.setDefeat(true);
}

static bool IsDefeated(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_StateManager.isDefeated();
}

// The script of the running context, for the action functions it names; empty when the script
// is gone or no longer registered.
static as::ScriptHandle CurrentScript() {
    as::Script* script = as::Context::current()->m_Script.get();
    if (script == nullptr || script->m_HandleIndex == as::HandlePtr::INVALID_INDEX ||
        as::g_HandleTable[script->m_HandleIndex].ptr != script) {
        script = nullptr;
    }
    return as::ScriptHandle(script);
}

static void SwitchAction(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Reaction].set("npc_action", func_name.c_str(), CurrentScript(), true, false,
                                            nullptr);
}

static void SwitchFind(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Find].set("npc_find", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchLost(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Lost].set("npc_lost", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchReturn(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Return].set("npc_return", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchEscaped(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Escaped].set("npc_escaped", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchEncount(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Encount].set("npc_encount", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchExit(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_Exit].set("npc_exit", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchExitByStar(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_ExitByStar].set("npc_exit_star", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchExitByFirstAttack(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_ExitByFirstAttack].set("npc_exit_first_attack", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchExitByDashAttack(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_ExitByDashAttack].set("npc_exit_dash_attack", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchExitByGimmick(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_Actions[ActionType_ExitByGimmick].set("npc_exit_gimmick", func_name.c_str(),
                                              CurrentScript(), true, false, nullptr);
}

static void SwitchTalk(NpcHandle handle, const as::string& func_name) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->setTalkEvent(func_name.c_str(), as::ScriptHandle(as::Context::current()->m_Script.get()));
}

static void ResetSwitch(NpcHandle handle) {
    as::Context::current()->done();
    handle->resetSwitch();
}

static void ResetSwitch(NpcHandle handle, s32 action_type) {
    as::Context::current()->done();
    handle->resetSwitch(action_type);
}

static void SwitchAll(NpcHandle handle) {
    as::Context::current()->done();
    handle->switchAll();
}

static void SwitchAll(NpcHandle handle, const as::string& name_space) {
    as::Context::current()->done();
    handle.get()->switchAll(name_space.c_str());
}

static void LockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = true;
}

static void UnlockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = false;
}

static void SetActionFlag(NpcHandle handle, bool set, s32 flg) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_ActionFlags = !set ? npc->m_ActionFlags & ~flg : npc->m_ActionFlags | flg;
}

static bool CheckActionFlag(NpcHandle handle, s32 flg) {
    as::Context::current()->done();
    return (handle->m_ActionFlags & flg) != 0;
}

static s32 GetAttackPower(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->attackPower;
}

static bool IsEnemy(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemy;
}

static bool IsEnemyItem(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemyItem;
}

static void SetEnemyItem(NpcHandle handle, bool set) {
    handle->setEnemyItem(set);
    as::Context::current()->done();
}

static void Undead(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = true;
}

static void UndeadOff(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = false;
}

static void SetDeleteOnEscaped(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnEscaped(is_delete);
}

static void SetDeleteOnDefeat(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnDefeat(is_delete);
}

static void SeparateHammerHit(NpcHandle handle, bool enable) {
    handle->setSeparateHammerHit(enable);
    as::Context::current()->done();
}

static math::Vec3 GetHammerHitSize(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitSize();
}

static void SetHammerHitSize(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitSize(v);
    as::Context::current()->done();
}

static math::Vec3 GetHammerHitOffsetPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitOffsetPos();
}

static void SetHammerHitOffsetPos(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitOffsetPos(v);
    as::Context::current()->done();
}

static void SetSwingHammerHit(NpcHandle handle, bool enable) {
    u32 reaction = static_cast<u32>(enable) - 1;
    handle->m_HitShape->findPart("hammerhit")->reaction = reaction;
    as::Context::current()->done();
}

static void SetEnableCollision_Fly(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

static void SetEnableCollision_FlyWeapon(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

static void DisableFind(NpcHandle handle) {
    handle->m_FindDisabled = true;
    as::Context::current()->done();
}

static void EnableFind(NpcHandle handle) {
    handle->m_FindDisabled = false;
    as::Context::current()->done();
}

static void PauseFind(NpcHandle handle) {
    handle->m_FindPaused = true;
    as::Context::current()->done();
}

static void ResumePauseFind(NpcHandle handle) {
    handle->m_FindPaused = false;
    as::Context::current()->done();
}

static void DisableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = true;
    as::Context::current()->done();
}

static void EnableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = false;
    as::Context::current()->done();
}

static void DisableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = true;
    as::Context::current()->done();
}

static void EnableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = false;
    as::Context::current()->done();
}

static void DisableBlcok(NpcHandle handle) {
    handle->m_BlockDisabled = true;
    as::Context::current()->done();
}

static void EnableBlock(NpcHandle handle) {
    handle->m_BlockDisabled = false;
    as::Context::current()->done();
}

static void SetProwlType(NpcHandle handle, s32 type) {
    handle->m_ProwlType = type;
    as::Context::current()->done();
}

static void DisableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = true;
    as::Context::current()->done();
}

static void EnableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = false;
    as::Context::current()->done();
}

static void EnableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = true;
}

static void DisableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = false;
}

static void InitFloating(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_Floating = npc->m_Data->floating;
}

static bool IsFloating(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Floating;
}

static void SetFloorOffset(NpcHandle handle, f32 floor_offset) {
    as::Context::current()->done();
    handle->m_FloorOffset = floor_offset;
}

static f32 GetFloorOffset(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FloorOffset;
}

static void FixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = true;
    as::Context::current()->done();
}

static void UnfixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = false;
    as::Context::current()->done();
}

static void PauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = true;
    as::Context::current()->done();
}

static void UnpauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = false;
    as::Context::current()->done();
}

static void SetNoAttentionTalking(NpcHandle handle, bool no_attention) {
    handle->setNoAttentionTalking(no_attention);
    as::Context::current()->done();
}

static void EnableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = true;
    as::Context::current()->done();
}

static void DisableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = false;
    as::Context::current()->done();
}

static void ForceReturn(NpcHandle handle) {
    handle->m_ForceReturn = true;
    as::Context::current()->done();
}

static bool IsFoundReturn(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FoundReturn;
}

static f32 GetWalkMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_WalkMoveSpeed;
}

static void SetWalkMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_WalkMoveSpeed = speed;
}

static f32 GetChaseMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ChaseMoveSpeed;
}

static void SetChaseMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_ChaseMoveSpeed = speed;
}

static void SetMoveSpeedToWalk(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_WalkMoveSpeed;
    as::Context::current()->done();
}

static void SetMoveSpeedToChase(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_ChaseMoveSpeed;
    as::Context::current()->done();
}

static void SetChaseSpeed(NpcHandle handle, f32 speed) {
    handle->m_ChaseMoveSpeed = speed;
    as::Context::current()->done();
}

static void ResetChaseSpeed(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_ChaseMoveSpeed = npc->m_Data != nullptr ? npc->m_Data->chaseSpeed : -1.0f;
    as::Context::current()->done();
}

static void RotToDispos(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_Dir = npc->m_FirstDir;
    as::Context::current()->done();
}

static bool IsPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isPreEntry();
}

static void ForceRunPreEntry(NpcHandle handle) {
    handle->forceRunPreEntry();
    as::Context::current()->done();
}

static void ClearPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    handle->clearPreEntry();
}

static void SetPreEntry(NpcHandle handle) {
    handle->setPreEntry();
    as::Context::current()->done();
}

static const math::Vec3& GetPreEntryPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

static f32 GetPreEntryDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

static const math::Vec3& GetOriginalPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

static void GetOriginalPos(NpcHandle handle, math::Vec3& pos) {
    math::Vec3 first = handle->m_FirstPos;
    pos = first;
    as::Context::current()->done();
}

static void GetOriginalPos(NpcHandle handle, f32& x, f32& y, f32& z) {
    math::Vec3 pos = handle->m_FirstPos;
    x = pos.get_x();
    y = pos.get_y();
    z = pos.get_z();
    as::Context::current()->done();
}

static void GetOriginalPosXZ(NpcHandle handle, f32& x, f32& z) {
    math::Vec2 xz(handle->m_FirstPos);
    x = xz.x;
    z = xz.y;
    as::Context::current()->done();
}

static void SetOriginalPos(NpcHandle handle, const math::Vec3& pos) {
    math::Vec3 firstPos = pos;
    handle->m_FirstPos = firstPos;
    as::Context::current()->done();
}

static f32 GetOriginalDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

static void SetOriginalDir(NpcHandle handle, f32 dir) {
    handle->m_FirstDir = dir;
    as::Context::current()->done();
}

static bool IsViewLine(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ViewLine;
}

static void GetViewParam(NpcHandle handle, f32& angle, f32& dist) {
    Npc* npc = handle.operator->();
    f32 viewAngle = npc->m_ViewAngle;
    f32 viewDist = npc->m_ViewDist;
    angle = viewAngle;
    dist = viewDist;
    as::Context::current()->done();
}

static void GetProwlParam(NpcHandle handle, math::Vec3& center, math::Vec3& size, f32& rot) {
    Npc* npc = handle.operator->();
    const wld::fld::npc::NpcArea& area = npc->m_ProwlArea;
    center = math::Vec3(area.center.x, area.center.y, area.center.z);
    size = math::Vec3(area.size.x, area.size.y, area.size.z);
    rot = area.rot;
    as::Context::current()->done();
}

static void GetTraceParam(NpcHandle handle, math::Vec3& center, math::Vec3& size, f32& rot) {
    Npc* npc = handle.operator->();
    const wld::fld::npc::NpcArea& area = npc->m_TraceArea;
    center = math::Vec3(area.center.x, area.center.y, area.center.z);
    size = math::Vec3(area.size.x, area.size.y, area.size.z);
    rot = area.rot;
    as::Context::current()->done();
}

static as::string GetTraceActionType(NpcHandle handle) {
    as::Context::current()->done();
    const char* type = handle->m_TraceActionType;
    return as::string(type != nullptr ? type : "");
}

static void SetViewParam(NpcHandle handle, f32 angle, f32 dist) {
    Npc* npc = handle.operator->();
    npc->m_ViewAngle = angle;
    npc->m_ViewDist = dist;
    npc->m_ViewUseDir = false;
    npc->m_ViewTarget = nullptr;
    as::Context::current()->done();
}

static void SetViewParamEx(NpcHandle handle, f32 angle, f32 dist, bool useDir) {
    Npc* npc = handle.operator->();
    npc->m_ViewAngle = angle;
    npc->m_ViewDist = dist;
    npc->m_ViewTarget = nullptr;
    npc->m_ViewUseDir = useDir;
    as::Context::current()->done();
}

static void DisableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags &= ~wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

static void EnableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

static void EnableRangeAction(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_RangeAction = true;
    npc->setAccessBalloonType(0, 0);
}

static void DisableRangeAction(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_RangeAction = false;
}

static void DisableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = true;
}

static void EnableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = false;
}

static as::string GetFieldExitItemSet(NpcHandle handle) {
    as::Context::current()->done();
    const char* set = handle->m_Data->fieldExitItemSet;
    if (set != nullptr) {
        return as::string(set);
    }
    return as::string("");
}

static bool IsAdditionalEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_AdditionalEntry;
}

static void ExitChild(NpcHandle handle) {
    Npc* npc = handle.get();
    if (npc != nullptr) {
        npc->exitChild();
    }
    as::Context::current()->done();
}

static bool IsChild(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    return npc != nullptr ? npc->m_IsChild : false;
}

static void AutoFind(NpcHandle handle) {
    handle->m_FindManually = false;
    as::Context::current()->done();
}

static void BeginEvent(NpcHandle handle, s32 event_state_type) {
    handle->beginEvent(event_state_type);
    as::Context::current()->done();
}

static void EndEvent(NpcHandle handle) {
    handle->endEvent();
    as::Context::current()->done();
}

static s32 GetExitReason(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ExitReason;
}

static void ChangeStateExit(NpcHandle handle, s32 reason) {
    handle->changeStateExit(reason);
    as::Context::current()->done();
}

static void SetDisableEventWait(NpcHandle handle, bool disable) {
    handle->setDisableEventWait(disable);
    as::Context::current()->done();
}

static void SetCheckToHitMap(NpcHandle handle, bool enable) {
    handle->setCheckToHitMap(enable);
    as::Context::current()->done();
}

static void SetCheckToHitMapLower(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

static void SetCheckToHitMapUpper(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapUpper(enable);
    as::Context::current()->done();
}

static void SetCheckToHitMapSide(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

static void setCheckMapLowerPosHigh(NpcHandle handle, bool enable) {
    Npc* npc = handle.operator->();
    npc->m_MapCheckFlags = (npc->m_MapCheckFlags & ~wld::fld::npc::MAP_CHECK_LOWER_POS_HIGH) |
                           (enable ? wld::fld::npc::MAP_CHECK_LOWER_POS_HIGH : 0);
    as::Context::current()->done();
}

static void SetHitShapeNoPushForPlayer(NpcHandle handle) {
    handle->m_HitShape->findPart(".")->reaction &= ~1u;
    as::Context::current()->done();
}

static void PushActionFirst(NpcHandle handle) {
    handle->pushActionFirst();
    as::Context::current()->done();
}

static void PopActionPrev(NpcHandle handle, bool state, bool anime, bool dir, bool prev_clear) {
    handle->popActionPrev(state, anime, dir, prev_clear);
    as::Context::current()->done();
}

static void PeriodActionPrevAnim(NpcHandle handle, const as::string& except) {
    handle.get()->periodActionPrevAnim(except.c_str());
    as::Context::current()->done();
}

static void EnableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = false;
    as::Context::current()->done();
}

static void DisableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = true;
    as::Context::current()->done();
}

static void SetProwlInterval(NpcHandle handle, f32 interval) {
    as::Context::current()->done();
    handle->m_ProwlInterval = interval;
}

static f32 GetProwlInterval(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    return npc->m_Prowl != nullptr ? npc->m_ProwlInterval : 0.0f;
}

static void SetProwlAreaPos(NpcHandle handle, math::Vec3 v) {
    nn::util::VectorStore(&handle->m_ProwlArea.center, v);
    as::Context::current()->done();
}

static s32 GetProwlOrder(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ProwlOrder;
}

static s32 GetProwlPointCount(NpcHandle handle) {
    as::Context::current()->done();
    return wld::fld::npc::PROWL_POINT_MAX;
}

static void SetProwlOrder(NpcHandle handle, s32 index) {
    as::Context::current()->done();
    handle->m_ProwlOrder = index;
    handle->m_ProwlOrderSet = true;
}

static void StartTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = true;
}

static void EndTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = false;
}

static void SetTraceProwlEnd(NpcHandle handle, bool in_prowl_end) {
    as::Context::current()->done();
    handle->setTraceProwlEnd(in_prowl_end);
}

static void SetTalkableIconOffset(NpcHandle handle, math::Vec3 offset) {
    math::Vec3 iconOffset = offset;
    handle->m_TalkableIconOffset = iconOffset;
    as::Context::current()->done();
}

static void SetPeraLUT(NpcHandle handle, const as::string& set_lut) {
    as::Context::current()->done();
}

static void SetReactionFlg(NpcHandle handle, u32 flg) {
    handle->m_ReactionFlags |= flg;
    as::Context::current()->done();
}

static void SetUrouroMoving(NpcHandle handle, bool flg) {
    handle->setUrouroMoving(flg);
    as::Context::current()->done();
}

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

static as::string GetDamageAnim(NpcHandle handle) {
    as::Context::current()->done();
    const std::string& anim = handle->m_DamageAnim;
    bool empty = anim.empty();
    const char* name = anim.c_str();
    return as::string(empty ? "\u30c0\u30e1\u30fc\u30b8" : name);
}

static void SetDamageAnim(NpcHandle handle, as::string damage_anim) {
    Npc* npc = handle.get();
    {
        std::string anim(damage_anim.c_str());
        npc->m_DamageAnim = anim;
    }
    as::Context::current()->done();
}

static as::string GetBattleSetID(NpcHandle handle) {
    as::Context::current()->done();
    return as::string(handle->m_BattleSetId.c_str());
}

static void SetBattleSetID(NpcHandle handle, const as::string& battle_set_id) {
    handle.get()->setBattleSetId(battle_set_id.c_str());
    as::Context::current()->done();
}

static void SetBattleSetID_Direct(NpcHandle handle, const as::string& battle_set_id) {
    handle.get()->setBattleSetIdDirect(battle_set_id.c_str());
    as::Context::current()->done();
}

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

static bool IsUrouroMoving(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_UrouroMoving;
}

static void SetAlive(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    npc->m_StateManager.setDefeat(false);
    math::Vec3 pos = npc->m_FirstPos;
    npc->m_Position = pos;
    npc->m_Dir = npc->m_FirstDir;
    if (!npc->m_DisposHidden) {
        npc->show();
    }
}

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

static bool IsAliveNoDefeat(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    if (npc == nullptr || npc->m_Dead) {
        return false;
    }
    if (!npc->m_Undead && npc->m_ExitReason != 0) {
        return false;
    }
    return !npc->m_StateManager.isDefeated();
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void RunMain(NpcHandle);
HIDDEN void SwitchMain(NpcHandle, const as::string&);
HIDDEN void SwitchMainNoExecute(NpcHandle, const as::string&);
static void SetEnableCollision_BoundWeapon(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_BOUND;
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_WEAPON;
    handle->setCheckToHitMapUpper(true);
    handle->setCheckToHitMapLower(true);
    handle->setCheckToHitMapSide(true);
    as::Context::current()->done();
}

// Whether Mario stands outside the NPC's trace area.
static bool CheckOutsideTrace(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.get();
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    return !wld::fld::npc::IsInsideArea(npc->m_TraceArea, mario);
}
HIDDEN void SetProwlParam(NpcHandle, math::Vec3, math::Vec3, f32);
HIDDEN void SetTraceParam(NpcHandle, math::Vec3, math::Vec3, f32);
HIDDEN void ResetViewParam(NpcHandle);
// Copies an area field by field.
static inline void CopyArea(wld::fld::npc::NpcArea& dst, const wld::fld::npc::NpcArea& src) {
    dst.center.x = src.center.x;
    dst.center.y = src.center.y;
    dst.center.z = src.center.z;
    dst.size.x = src.size.x;
    dst.size.y = src.size.y;
    dst.size.z = src.size.z;
    dst.rot = src.rot;
}

static void ResetProwlParam(NpcHandle handle) {
    Npc* npc = handle.get();
    CopyArea(npc->m_ProwlArea, npc->m_DisposProwlArea);
    npc->m_ProwlType = npc->m_DisposProwlType;
    as::Context::current()->done();
}

static void ResetTraceParam(NpcHandle handle) {
    Npc* npc = handle.get();
    CopyArea(npc->m_TraceArea, npc->m_DisposTraceArea);
    as::Context::current()->done();
}

HIDDEN void SetRangeActionFunc(NpcHandle, as::string, as::string);
HIDDEN NpcHandle Entry(as::string&, bool);
HIDDEN NpcHandle Entry(as::string&, bool, const math::Vec3&);
HIDDEN NpcHandle Entry(as::string&, bool, const math::Vec3&, f32);
HIDDEN NpcHandle EntryGenerate(DisposData&);
HIDDEN NpcHandle EntryGenerate(DisposData&, const math::Vec3&);
HIDDEN NpcHandle EntryGenerate(DisposData&, const math::Vec3&, f32);
HIDDEN NpcHandle EntryChild(const as::string&, const as::string&, NpcHandle);
HIDDEN NpcHandle EntryNoChild(const as::string&, const as::string&, NpcHandle);
static void WaitIsReady(NpcHandle handle) {
    bool ready = handle.get()->m_StateReady;
    as::Context* context = as::Context::current();
    if (ready) {
        context->done();
    } else {
        context->wait();
    }
}

HIDDEN void Delete(NpcHandle, bool);
static NpcHandle GetParent(NpcHandle handle) {
    as::Context::current()->done();
    return NpcHandle(handle->m_Parent);
}

HIDDEN void ResetRotNecessary(NpcHandle);
static void ForceFind(NpcHandle handle) {
    if (sys::GetActiveSystemFlags() == 0) {
        handle->m_FindManually = true;
    }
    as::Context::current()->done();
}

static bool IsStatusFind(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isState(wld::fld::npc::NPC_STATE_FIND_PLAYER);
}

static bool IsCanceledFind(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isState(wld::fld::npc::NPC_STATE_FIND_PLAYER);
}

// Whether a running context is held: paused, stopped by the run control, or held by its flags.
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

static bool IsRunningAction(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ActionScripts.isBusy();
}

static bool IsPausedAction(NpcHandle handle) {
    as::Context::current()->done();
    wld::chr::ActionScripts& actions = handle.get()->m_ActionScripts;
    for (u32 i = 0; i < actions.m_Num; i++) {
        as::Context* context = actions.m_Funcs[i].m_Context.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING && IsHeld(context)) {
            return true;
        }
    }
    return false;
}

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

static bool IsPausedMain(NpcHandle handle) {
    as::Context::current()->done();
    as::Context* main = handle->m_ActionScripts.m_Funcs[wld::fld::npc::ACTION_TYPE_MAIN].m_Context.get();
    if (main == nullptr || main->m_State != as::Context::STATE_RUNNING) {
        return false;
    }
    return IsHeld(main);
}

HIDDEN void ChangeStateLost(NpcHandle);
HIDDEN void ChangeStateEventWait(NpcHandle, bool);
HIDDEN void ChangeStateEventWaitAll(bool);
HIDDEN void ChangeStateReactionWind(NpcHandle);
static void ClearActionPrev(NpcHandle handle) {
    Npc* npc = handle.get();
    npc->m_PrevAnime = "";
    npc->m_PrevMotion = "";
    npc->m_PrevDir = 0.0f;
    as::Context::current()->done();
}

static void PushActionPrev(NpcHandle handle) {
    handle.get()->pushActionPrev();
    as::Context::current()->done();
}

static void PeriodActionPrevAnim(NpcHandle handle) {
    handle.get()->periodActionPrevAnim(nullptr);
    as::Context::current()->done();
}

HIDDEN void PlayEncountAnim(NpcHandle);
HIDDEN void EntryDefeatedEffect(NpcHandle);
static bool IsNoProwl(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    if (npc->m_ProwlDisabled || npc->m_Prowl == nullptr) {
        return true;
    }
    if (npc->m_DisposProwlArea.size.x != 0.0f) {
        return false;
    }
    return handle->m_DisposProwlArea.size.z == 0.0f;
}

// A wait of 1000 to 1500 frames between two prowl moves, or 0 for an NPC without a prowl route.
static f32 GetProwlIntervalWithRandom(NpcHandle handle) {
    as::Context::current()->done();
    if (handle.get()->m_Prowl == nullptr) {
        return 0.0f;
    }
    std::uniform_int_distribution<s32> dist(0, 500);
    return dist(math::g_RandomEngine) + 1000.0f;
}

HIDDEN math::Vec3 GetProwlPoint(NpcHandle, s32);
HIDDEN void AutoProwl(NpcHandle);
HIDDEN math::Vec3 GetProwlPos(NpcHandle);
static bool IsOutsideProwl(NpcHandle handle) {
    as::Context::current()->done();
    wld::fld::npc::NpcArea area = handle.get()->m_ProwlArea;
    return !wld::fld::npc::IsInsideArea(area, handle.operator->());
}

static bool IsOutsideTrace(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    return !wld::fld::npc::IsInsideArea(npc->m_TraceArea, npc);
}
HIDDEN void ReturnTraceWalk(NpcHandle, bool);
HIDDEN bool IsEnterBattleLeader(NpcHandle);
HIDDEN void SetFearNpcList(NpcHandle, const CScriptArray&);
HIDDEN void SetFearHarikoList(NpcHandle, const CScriptArray&);
HIDDEN as::ScriptHandle GetScript(NpcHandle);
HIDDEN void LoadModel(const as::string&);
HIDDEN bool IsLoadedModel();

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
