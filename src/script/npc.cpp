// The script namespace `npc`: field NPCs and enemies (their setup records, state, actions,
// prowling and view).

#include <new>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "wld/fld/npc/dispos_data.h"
#include "wld/fld/npc/npc.h"

using wld::fld::npc::DisposData;
using wld::fld::npc::Npc;
using wld::fld::npc::NpcHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE void ConstructDisposData(DisposData* self) {
    new (self) DisposData();
}

NATIVE void DestructDisposData(DisposData* self) {
    self->~DisposData();
}

NATIVE as::string get_m_name(const DisposData* self) {
    return self->name;
}

NATIVE as::string get_m_npc_Id(const DisposData* self) {
    return self->npcId;
}

NATIVE as::string get_m_btlSetId(const DisposData* self) {
    return self->btlSetId;
}

NATIVE as::string get_m_func_INIT(const DisposData* self) {
    return self->funcInit;
}

NATIVE as::string get_m_func_ENTRY(const DisposData* self) {
    return self->funcEntry;
}

NATIVE as::string get_m_func_MAIN(const DisposData* self) {
    return self->funcMain;
}

NATIVE as::string get_m_func_TALK(const DisposData* self) {
    return self->funcTalk;
}

NATIVE as::string get_m_func_ACTION(const DisposData* self) {
    return self->funcAction;
}

NATIVE as::string get_m_func_EXIT(const DisposData* self) {
    return self->funcExit;
}

NATIVE as::string get_m_func_ESCAPE(const DisposData* self) {
    return self->funcEscape;
}

NATIVE void set_m_name(as::string& value, DisposData* self) {
    self->name = value;
}

NATIVE void set_m_npc_Id(as::string& value, DisposData* self) {
    self->npcId = value;
}

NATIVE void set_m_btlSetId(as::string& value, DisposData* self) {
    self->btlSetId = value;
}

NATIVE void set_m_func_INIT(as::string& value, DisposData* self) {
    self->funcInit = value;
}

NATIVE void set_m_func_ENTRY(as::string& value, DisposData* self) {
    self->funcEntry = value;
}

NATIVE void set_m_func_MAIN(as::string& value, DisposData* self) {
    self->funcMain = value;
}

NATIVE void set_m_func_TALK(as::string& value, DisposData* self) {
    self->funcTalk = value;
}

NATIVE void set_m_func_ACTION(as::string& value, DisposData* self) {
    self->funcAction = value;
}

NATIVE void set_m_func_EXIT(as::string& value, DisposData* self) {
    self->funcExit = value;
}

NATIVE void set_m_func_ESCAPE(as::string& value, DisposData* self) {
    self->funcEscape = value;
}

NATIVE void Show(NpcHandle handle) {
    as::Context::current()->done();
    handle->show();
}

NATIVE void Hide(NpcHandle handle) {
    as::Context::current()->done();
    handle->hide();
}

NATIVE void SetDefeat(NpcHandle handle) {
    as::Context::current()->done();
    handle.get()->m_StateManager.setDefeat(true);
}

NATIVE bool IsDefeated(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_StateManager.isDefeated();
}

NATIVE void ResetSwitch(NpcHandle handle) {
    as::Context::current()->done();
    handle->resetSwitch();
}

NATIVE void ResetSwitch(NpcHandle handle, s32 action_type) {
    as::Context::current()->done();
    handle->resetSwitch(action_type);
}

NATIVE void SwitchAll(NpcHandle handle) {
    as::Context::current()->done();
    handle->switchAll();
}

NATIVE void SwitchAll(NpcHandle handle, const as::string& name_space) {
    as::Context::current()->done();
    handle.get()->switchAll(name_space.c_str());
}

NATIVE void LockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = true;
}

NATIVE void UnlockState(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_StateLocked = false;
}

NATIVE void SetActionFlag(NpcHandle handle, bool set, s32 flg) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_ActionFlags = !set ? npc->m_ActionFlags & ~flg : npc->m_ActionFlags | flg;
}

NATIVE bool CheckActionFlag(NpcHandle handle, s32 flg) {
    as::Context::current()->done();
    return (handle->m_ActionFlags & flg) != 0;
}

NATIVE s32 GetAttackPower(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Data->attackPower;
}

NATIVE bool IsEnemy(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemy;
}

NATIVE bool IsEnemyItem(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_IsEnemyItem;
}

NATIVE void SetEnemyItem(NpcHandle handle, bool set) {
    handle->setEnemyItem(set);
    as::Context::current()->done();
}

NATIVE void Undead(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = true;
}

NATIVE void UndeadOff(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Undead = false;
}

NATIVE void SetDeleteOnEscaped(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnEscaped(is_delete);
}

NATIVE void SetDeleteOnDefeat(NpcHandle handle, bool is_delete) {
    as::Context::current()->done();
    handle->setDeleteOnDefeat(is_delete);
}

NATIVE void SeparateHammerHit(NpcHandle handle, bool enable) {
    handle->setSeparateHammerHit(enable);
    as::Context::current()->done();
}

NATIVE math::Vec3 GetHammerHitSize(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitSize();
}

NATIVE void SetHammerHitSize(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitSize(v);
    as::Context::current()->done();
}

NATIVE math::Vec3 GetHammerHitOffsetPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle->getHammerHitOffsetPos();
}

NATIVE void SetHammerHitOffsetPos(NpcHandle handle, math::Vec3 v) {
    handle->setHammerHitOffsetPos(v);
    as::Context::current()->done();
}

NATIVE void SetEnableCollision_Fly(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

NATIVE void SetEnableCollision_FlyWeapon(NpcHandle handle) {
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_COLLISION_FLY;
    as::Context::current()->done();
}

NATIVE void DisableFind(NpcHandle handle) {
    handle->m_FindDisabled = true;
    as::Context::current()->done();
}

NATIVE void EnableFind(NpcHandle handle) {
    handle->m_FindDisabled = false;
    as::Context::current()->done();
}

NATIVE void PauseFind(NpcHandle handle) {
    handle->m_FindPaused = true;
    as::Context::current()->done();
}

NATIVE void ResumePauseFind(NpcHandle handle) {
    handle->m_FindPaused = false;
    as::Context::current()->done();
}

NATIVE void DisableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = true;
    as::Context::current()->done();
}

NATIVE void EnableVehicleHornFind(NpcHandle handle) {
    handle->m_VehicleHornFindDisabled = false;
    as::Context::current()->done();
}

NATIVE void DisableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = true;
    as::Context::current()->done();
}

NATIVE void EnableAreaEncount(NpcHandle handle) {
    handle->m_AreaEncountDisabled = false;
    as::Context::current()->done();
}

NATIVE void DisableBlcok(NpcHandle handle) {
    handle->m_BlockDisabled = true;
    as::Context::current()->done();
}

NATIVE void EnableBlock(NpcHandle handle) {
    handle->m_BlockDisabled = false;
    as::Context::current()->done();
}

NATIVE void SetProwlType(NpcHandle handle, s32 type) {
    handle->m_ProwlType = type;
    as::Context::current()->done();
}

NATIVE void DisableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = true;
    as::Context::current()->done();
}

NATIVE void EnableProwl(NpcHandle handle) {
    handle->m_ProwlDisabled = false;
    as::Context::current()->done();
}

NATIVE void EnableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = true;
}

NATIVE void DisableFloating(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_Floating = false;
}

NATIVE void InitFloating(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    npc->m_Floating = npc->m_Data->floating;
}

NATIVE bool IsFloating(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_Floating;
}

NATIVE void SetFloorOffset(NpcHandle handle, f32 floor_offset) {
    as::Context::current()->done();
    handle->m_FloorOffset = floor_offset;
}

NATIVE f32 GetFloorOffset(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FloorOffset;
}

NATIVE void FixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = true;
    as::Context::current()->done();
}

NATIVE void UnfixDirOnTalk(NpcHandle handle) {
    handle->m_FixDirOnTalk = false;
    as::Context::current()->done();
}

NATIVE void PauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = true;
    as::Context::current()->done();
}

NATIVE void UnpauseMainByTalkable(NpcHandle handle) {
    handle->m_PauseMainByTalkable = false;
    as::Context::current()->done();
}

NATIVE void SetNoAttentionTalking(NpcHandle handle, bool no_attention) {
    handle->setNoAttentionTalking(no_attention);
    as::Context::current()->done();
}

NATIVE void EnableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = true;
    as::Context::current()->done();
}

NATIVE void DisableReturn(NpcHandle handle) {
    handle->m_ReturnEnabled = false;
    as::Context::current()->done();
}

NATIVE void ForceReturn(NpcHandle handle) {
    handle->m_ForceReturn = true;
    as::Context::current()->done();
}

NATIVE bool IsFoundReturn(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FoundReturn;
}

NATIVE f32 GetWalkMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_WalkMoveSpeed;
}

NATIVE void SetWalkMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_WalkMoveSpeed = speed;
}

NATIVE f32 GetChaseMoveSpeed(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ChaseMoveSpeed;
}

NATIVE void SetChaseMoveSpeed(NpcHandle handle, f32 speed) {
    as::Context::current()->done();
    handle->m_ChaseMoveSpeed = speed;
}

NATIVE void SetMoveSpeedToWalk(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_WalkMoveSpeed;
    as::Context::current()->done();
}

NATIVE void SetMoveSpeedToChase(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_MoveSpeed = npc->m_ChaseMoveSpeed;
    as::Context::current()->done();
}

NATIVE void SetChaseSpeed(NpcHandle handle, f32 speed) {
    handle->m_ChaseMoveSpeed = speed;
    as::Context::current()->done();
}

NATIVE void ResetChaseSpeed(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_ChaseMoveSpeed = npc->m_Data != nullptr ? npc->m_Data->chaseSpeed : -1.0f;
    as::Context::current()->done();
}

NATIVE void RotToDispos(NpcHandle handle) {
    Npc* npc = handle.operator->();
    npc->m_Dir = npc->m_FirstDir;
    as::Context::current()->done();
}

NATIVE bool IsPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->isPreEntry();
}

NATIVE void ForceRunPreEntry(NpcHandle handle) {
    handle->forceRunPreEntry();
    as::Context::current()->done();
}

NATIVE void ClearPreEntry(NpcHandle handle) {
    as::Context::current()->done();
    handle->clearPreEntry();
}

NATIVE void SetPreEntry(NpcHandle handle) {
    handle->setPreEntry();
    as::Context::current()->done();
}

NATIVE const math::Vec3& GetPreEntryPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

NATIVE f32 GetPreEntryDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

NATIVE const math::Vec3& GetOriginalPos(NpcHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

NATIVE void GetOriginalPos(NpcHandle handle, math::Vec3& pos) {
    pos = handle->m_FirstPos;
    as::Context::current()->done();
}

NATIVE void GetOriginalPos(NpcHandle handle, f32& x, f32& y, f32& z) {
    const math::Vec3& pos = handle->m_FirstPos;
    x = pos.get_x();
    y = pos.get_y();
    z = pos.get_z();
    as::Context::current()->done();
}

NATIVE void GetOriginalPosXZ(NpcHandle handle, f32& x, f32& z) {
    math::Vec2 xz(handle->m_FirstPos);
    x = xz.x;
    z = xz.y;
    as::Context::current()->done();
}

NATIVE void SetOriginalPos(NpcHandle handle, const math::Vec3& pos) {
    math::Vec3 firstPos = pos;
    handle->m_FirstPos = firstPos;
    as::Context::current()->done();
}

NATIVE f32 GetOriginalDir(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

NATIVE void SetOriginalDir(NpcHandle handle, f32 dir) {
    handle->m_FirstDir = dir;
    as::Context::current()->done();
}

NATIVE bool IsViewLine(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ViewLine;
}

NATIVE void GetViewParam(NpcHandle handle, f32& angle, f32& dist) {
    Npc* npc = handle.operator->();
    f32 viewAngle = npc->m_ViewAngle;
    f32 viewDist = npc->m_ViewDist;
    angle = viewAngle;
    dist = viewDist;
    as::Context::current()->done();
}

NATIVE void SetViewParam(NpcHandle handle, f32 angle, f32 dist) {
    Npc* npc = handle.operator->();
    npc->m_ViewAngle = angle;
    npc->m_ViewDist = dist;
    npc->m_ViewUseDir = false;
    npc->m_ViewTarget = nullptr;
    as::Context::current()->done();
}

NATIVE void SetViewParamEx(NpcHandle handle, f32 angle, f32 dist, bool useDir) {
    Npc* npc = handle.operator->();
    npc->m_ViewAngle = angle;
    npc->m_ViewDist = dist;
    npc->m_ViewTarget = nullptr;
    npc->m_ViewUseDir = useDir;
    as::Context::current()->done();
}

NATIVE void DisableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags &= ~wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

NATIVE void EnableTalk(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_HitCheckFlags |= wld::chr::CHECK_FLG_PLAYER_ACCESS;
}

NATIVE void DisableRangeAction(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_RangeAction = false;
}

NATIVE void DisableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = true;
}

NATIVE void EnableFreeFall(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_FreeFallDisabled = false;
}

NATIVE bool IsAdditionalEntry(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_AdditionalEntry;
}

NATIVE void AutoFind(NpcHandle handle) {
    handle->m_FindManually = false;
    as::Context::current()->done();
}

NATIVE void BeginEvent(NpcHandle handle, s32 event_state_type) {
    handle->beginEvent(event_state_type);
    as::Context::current()->done();
}

NATIVE void EndEvent(NpcHandle handle) {
    handle->endEvent();
    as::Context::current()->done();
}

NATIVE s32 GetExitReason(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ExitReason;
}

NATIVE void ChangeStateExit(NpcHandle handle, s32 reason) {
    handle->changeStateExit(reason);
    as::Context::current()->done();
}

NATIVE void SetDisableEventWait(NpcHandle handle, bool disable) {
    handle->setDisableEventWait(disable);
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMap(NpcHandle handle, bool enable) {
    handle->setCheckToHitMap(enable);
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMapLower(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMapUpper(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapUpper(enable);
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMapSide(NpcHandle handle, bool enable) {
    handle->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

NATIVE void PushActionFirst(NpcHandle handle) {
    handle->pushActionFirst();
    as::Context::current()->done();
}

NATIVE void PopActionPrev(NpcHandle handle, bool state, bool anime, bool dir, bool prev_clear) {
    handle->popActionPrev(state, anime, dir, prev_clear);
    as::Context::current()->done();
}

NATIVE void PeriodActionPrevAnim(NpcHandle handle, const as::string& except) {
    handle.get()->periodActionPrevAnim(except.c_str());
    as::Context::current()->done();
}

NATIVE void EnableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = false;
    as::Context::current()->done();
}

NATIVE void DisableEncountAnim(NpcHandle handle) {
    handle->m_EncountAnimDisabled = true;
    as::Context::current()->done();
}

NATIVE void SetProwlInterval(NpcHandle handle, f32 interval) {
    as::Context::current()->done();
    handle->m_ProwlInterval = interval;
}

NATIVE f32 GetProwlInterval(NpcHandle handle) {
    as::Context::current()->done();
    Npc* npc = handle.operator->();
    return npc->m_Prowl != nullptr ? npc->m_ProwlInterval : 0.0f;
}

NATIVE void SetProwlAreaPos(NpcHandle handle, math::Vec3 v) {
    nn::util::VectorStore(&handle->m_ProwlAreaPos, v);
    as::Context::current()->done();
}

NATIVE s32 GetProwlOrder(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_ProwlOrder;
}

NATIVE s32 GetProwlPointCount(NpcHandle handle) {
    as::Context::current()->done();
    return wld::fld::npc::PROWL_POINT_MAX;
}

NATIVE void StartTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = true;
}

NATIVE void EndTraceRecord(NpcHandle handle) {
    as::Context::current()->done();
    handle->m_TraceRecord = false;
}

NATIVE void SetTraceProwlEnd(NpcHandle handle, bool in_prowl_end) {
    as::Context::current()->done();
    handle->setTraceProwlEnd(in_prowl_end);
}

NATIVE void SetTalkableIconOffset(NpcHandle handle, math::Vec3 offset) {
    math::Vec3 iconOffset = offset;
    handle->m_TalkableIconOffset = iconOffset;
    as::Context::current()->done();
}

NATIVE void SetPeraLUT(NpcHandle handle, const as::string& set_lut) {
    as::Context::current()->done();
}

NATIVE void SetReactionFlg(NpcHandle handle, u32 flg) {
    handle->m_ReactionFlags |= flg;
    as::Context::current()->done();
}

NATIVE void SetUrouroMoving(NpcHandle handle, bool flg) {
    handle->setUrouroMoving(flg);
    as::Context::current()->done();
}

NATIVE bool IsUrouroMoving(NpcHandle handle) {
    as::Context::current()->done();
    return handle->m_UrouroMoving;
}
