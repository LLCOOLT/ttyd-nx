// The battle's units (wld::btl::unit::BTLUNIT) and their parts (UNITPARTS): how a unit enters and leaves the
// battle, its statuses, badges, HP and FP, its events, poses and sounds. At the end: the player's guard and
// Superguard, and the help window of the action commands.

// FAKE: the hash of a table search escapes, as in the original (BattleActionCommandGuardMain).
#define SND_FND_STRING_FIND_HASH_ESCAPES
#include "wld/btl/disp/constants.h"
#include "wld/fld/find_function.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/system.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "as/register.h"
#include "gfx/anim/anim_set.h"
#include "gfx/charge_component.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/fade.h"
#include "snd/fnd/crc32.h"
#include "snd/manager.h"
#include "snd/param.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "wld/base/model.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/event.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/stage.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_guard.h"
#include "wld/btl/unit/lecture/constants.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/work.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace btl {
/** Defined in work.cpp. */
void BattleSetUnitPtr(BattleWork* work, s32 id, unit::BTLUNIT* unit);

namespace unit {

/** Forgets the script a handle names. */
inline void InvalidateContext(as::ContextHandle& handle) {
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    handle.m_Serial = 0;
    handle.m_Ptr = nullptr;
}

/** Gives every field of a new unit its starting value. */
inline void BTLUNIT::clear() {
    m_Id = 0;
    m_KindBase = "UNITKIND_NULL";
    m_DataKindId = 0;
    m_KindMonosiri = "";
    m_Kind = "UNITKIND_NULL";
    m_PartyNumber = -1;
    m_Belong = 0;
    m_Rank = 0;
    m_KindId = 0;
    std::memset(&m_FixData, 0, offsetof(BTLUNIT, pad_2b8) - offsetof(BTLUNIT, m_FixData));

    m_HomePosition = math::Vec3::Zero();
    m_Position = math::Vec3::Zero();
    reserved_2e0 = math::Vec3::Zero();
    m_DispOffset = math::Vec3::Zero();
    m_BaseRotate = math::Vec3::Zero();
    m_Rotate = math::Vec3::Zero();
    m_RotateOffset = math::Vec3::Zero();
    m_RotateOffsetCenter = math::Vec3::Zero();
    m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    m_BaseScale = math::Vec3(1.0f, 1.0f, 1.0f);
    m_MsgOffset = math::Vec3::Zero();
    m_TogeOffset = math::Vec3::Zero();
    m_PositionItemBaseOffset = math::Vec3::Zero();
    m_PositionItemOffset = math::Vec3::Zero();
    m_StatusEffectOffset = math::Vec3::Zero();
    m_SleepEffectOffset = math::Vec3::Zero();
    m_FreezeEffectOffset = math::Vec3::Zero();
    m_FreezeEffectScale = math::Vec3(1.0f, 1.0f, 1.0f);
    m_BiribiriEffectOffset = math::Vec3::Zero();
    m_ConfuseBikkuriOffset = math::Vec3::Zero();

    m_Width = 0;
    m_Height = 0;
    m_StatusIconOffsetX = 0;
    m_StatusIconOffsetY = 0;
    m_HPGaugeOffsetX = 0;
    m_HPGaugeOffsetY = 0;
    m_CutBaseOffset = math::Vec3::Zero();
    m_CutWidth = 0.0f;
    m_CutHeight = 0.0f;
    m_BintaHitOffset = math::Vec3::Zero();
    m_KissHitOffset = math::Vec3::Zero();

    m_Attribute = 0;
    m_BaseMaxFp = 0;
    m_BaseMaxHp = 0;
    m_Hp = 0;
    m_MaxFp = 0;
    m_MaxHp = 0;
    m_Fp = 0;
    m_StatusMg = 1.0f;
    m_BaseStatusMg = 1.0f;
    m_Regist = nullptr;
    std::memset(&m_Status, 0,
                sizeof(m_Status) + sizeof(m_DispStatus) + sizeof(m_PrevStatus) + sizeof(m_StatusFlags) + sizeof(m_ProtectId));

    m_MoveStartPosition = math::Vec3::Zero();
    m_MovePosition = math::Vec3::Zero();
    m_MoveTargetPosition = math::Vec3::Zero();
    m_MoveFrame = 0.0f;
    m_MoveSpeed = 0.0f;
    m_FallAccel = 0.0f;
    m_JumpSpeed = 0.0f;
    m_MoveAngle = 0.0f;
    m_MoveDistance = 0.0f;
    m_JumpHeight = 0.0f;
    m_MoveDirection = 0;
    m_FaceDirection = 0;
    m_RotDir = 0.0f;
    m_JumpStep = math::Vec3::Zero();
    std::memset(&m_JumpAngle, 0, offsetof(BTLUNIT, m_MoveMode) + sizeof(m_MoveMode) - offsetof(BTLUNIT, m_JumpAngle));

    m_JumpSound = nullptr;
    m_LandSound = nullptr;
    m_JumpSoundName[0] = '\0';
    m_LandSoundName[0] = '\0';

    m_HpGaugeMode = HPGAUGE_MODE_TO;
    m_HpGaugeFlags = 0;
    m_HpGaugeTimer = 0.0f;
    m_HpGaugeTime = 0;
    m_HpGaugeDelayTimer = 0.0f;
    m_HpGaugeRateTo = 0.0f;
    m_HpGaugeDelayTime = 0;
    m_HpGaugeFrom = 0;
    m_HpGaugeTo = 0;
    m_HpGaugeRateFrom = 0.0f;
    m_TalkSound[0] = '\0';

    for (s32 i = 0; i < UNIT_WORK_MAX; i++) {
        m_UnitWork[i] = UnitWork(0);
        m_UnitWorkVec3[i] = math::Vec3();
        m_UnitWorkVoiceHandle[i].Invalidate();
        m_UnitWorkItemHandle[i].assign(nullptr);
        m_UnitWorkEffectHandle[i].assign(nullptr);
        m_UnitWorkEftHandle[i].m_Effect = nullptr;
    }

    std::memset(&m_DamageParts, 0, offsetof(BTLUNIT, m_TurnAttackedCount) - offsetof(BTLUNIT, m_DamageParts));
    m_AttackWeaponId = "";
    m_DamageWeaponId = "";

    m_DamageUnitId = -1;
    m_ScriptRes.assign(nullptr);
    m_WaitEvent.m_Name[0] = '\0';
    m_UnisonPhaseEvent.m_Name[0] = '\0';
    m_PhaseEvent.m_Name[0] = '\0';
    m_AttackEvent.m_Name[0] = '\0';
    m_ConfusionEvent.m_Name[0] = '\0';
    m_DamageEvent.m_Name[0] = '\0';
    m_EntryEvent.m_Name[0] = '\0';
    m_CeilFallEvent.m_Name[0] = '\0';
    m_ActEndEvent.m_Name[0] = '\0';
    InvalidateContext(m_InitEventContext);
    m_WaitEvent.m_Func = UnitWork(0);
    InvalidateContext(m_WaitEventContext);
    InvalidateContext(m_WaitSubEventContext);
    m_UnisonPhaseEvent.m_Func = UnitWork(0);
    m_PhaseEvent.m_Func = UnitWork(0);
    InvalidateContext(m_PhaseEventContext);
    m_AttackEvent.m_Func = UnitWork(0);
    InvalidateContext(m_AttackEventContext);
    m_AttackEventMode = 0;
    m_ConfusionEvent.m_Func = UnitWork(0);
    InvalidateContext(m_ConfusionEventContext);
    m_DamageEvent.m_Func = UnitWork(0);
    InvalidateContext(m_DamageEventContext);
    m_EntryEvent.m_Func = UnitWork(0);
    InvalidateContext(m_EntryEventContext);
    m_CeilFallEvent.m_Func = UnitWork(0);
    InvalidateContext(m_CeilFallEventContext);
    m_ActEndEvent.m_Func = UnitWork(0);
    InvalidateContext(m_ActEndEventContext);

    m_DataEventSerial = 100;
    InvalidateContext(m_DataEventChildContext);
    m_CounteredEvent = 0;
    m_TalkBodyId = -1;
    m_TalkPose = nullptr;
    m_TalkPoseName[0] = '\0';
    m_StayPose = nullptr;
    m_StayPoseName[0] = '\0';
    m_AnimeAutoBlendEnabled = false;
    m_AnimeAutoBlendFirst = false;
    m_AnimeAutoBlendFrame = 30.0f;
    m_AnimeAutoBlend = false;
    m_AnimeAutoBlendCount = 0;
    m_AnimeAutoBlendPose = nullptr;
    m_AnimeAutoBlendPoseName[0] = '\0';

    std::memset(&m_BadgePinchDeLucky, 0, offsetof(BTLUNIT, m_PossessionItem) - offsetof(BTLUNIT, m_BadgePinchDeLucky));
    m_PossessionItem = "ITEM_NULL";
    m_PossessionItemIcon.assign(nullptr);
    m_HeldItem = "ITEM_NULL";
    m_StolenItem = "ITEM_NULL";
    m_StolenItemIcon.assign(nullptr);
    std::memset(&m_ItemList, 0, offsetof(BTLUNIT, m_MoveColorLvTarget) - offsetof(BTLUNIT, m_ItemList));
    m_MoveColorLvTarget = 0.0f;
    m_MoveColorLv = 0.0f;
    m_KindWork = nullptr;
    m_KindWorkFree = nullptr;

    reserved_1740.assign(nullptr);
    m_SleepEffect.assign(nullptr);
    m_FireEffect.assign(nullptr);
    m_FreezeEffect.assign(nullptr);
    m_FreezeStarted = false;
    m_FreezeDelay = 0.0f;
    m_FreezeBreak = false;
    m_BiribiriEffect.assign(nullptr);
    m_HideEffect.assign(nullptr);
    m_BurnDamageFlameState = 0;
    m_BurnDamageFlameActive = 0;
    m_BurnDamageFlameTime = 0.0f;
    m_BurnDamageFlameScale = 0.0f;
    m_BurnDamageFlameEffect.assign(nullptr);
    m_BurnDamageSound.Invalidate();
    m_BurnDamageVib.Invalidate();
    m_BigSmokeEffect.assign(nullptr);
    m_Big = false;
    m_SmallSmokeEffect.assign(nullptr);
    m_Small = false;
    reserved_18b0.assign(nullptr);
    m_TuyotuyoEffect.assign(nullptr);
    m_TuyotuyoEffectTime = 0.0f;
    m_YowayowaEffect.assign(nullptr);
    m_YowayowaEffectTime = 0.0f;

    std::memset(&reserved_19f0, 0, sizeof(reserved_19f0) + sizeof(m_AttackCount));
    std::memset(&m_StatusIconWork, 0,
                offsetof(BTLUNIT, m_StatusChangeSerial) + sizeof(m_StatusChangeSerial) -
                    offsetof(BTLUNIT, m_StatusIconWork));
    m_SoundSignalAddName = "";
}

/** Gives every field of a new unit's part its starting value. */
inline void UNITPARTS::clear() {
    m_HomePosition = math::Vec3::Zero();
    m_Position = math::Vec3::Zero();
    m_OffsetPos = math::Vec3::Zero();
    m_DispOffset = math::Vec3::Zero();
    m_BaseRotate = math::Vec3::Zero();
    m_Rotate = math::Vec3::Zero();
    m_RotateOffset = math::Vec3::Zero();
    m_Scale = math::Vec3::Zero();
    m_BaseScale = math::Vec3::Zero();
    m_ShadowScale = 0.0f;
    m_EffectOffsetY = 0.0f;

    m_MoveStartPosition = math::Vec3::Zero();
    m_MovePosition = math::Vec3::Zero();
    m_MoveTargetPosition = math::Vec3::Zero();
    m_JumpFrame = 0.0f;
    m_MoveSpeed = 0.0f;
    m_FallAccel = 0.0f;
    m_JumpSpeed = 0.0f;
    m_MoveAngle = 0.0f;
    m_MoveDistance = 0.0f;
    m_MoveElapsed = 0.0f;
    m_MoveDirection = 0;
    m_RotDir = 0.0f;
    m_FaceDirection = 0;
    reserved_130 = math::Vec3::Zero();
    std::memset(reserved_140, 0, sizeof(reserved_140) + sizeof(m_MoveMode));
    m_JumpSound = nullptr;
    m_LandSound = nullptr;
    m_JumpSoundName[0] = '\0';
    m_LandSoundName[0] = '\0';

    m_HitBaseOffset = math::Vec3::Zero();
    m_HitOffset = math::Vec3::Zero();
    for (s32 i = 0; i < UNIT_WORK_MAX; i++) {
        m_PartsWork[i] = UnitWork(0);
        m_PartsWorkVoiceHandle[i].Invalidate();
    }
    m_HitCursorBaseOffset = math::Vec3::Zero();
    m_HitCursorOffset = math::Vec3::Zero();
    std::memset(&m_HitSortOffset, 0, offsetof(UNITPARTS, m_PoseTable) - offsetof(UNITPARTS, m_HitSortOffset));
    m_PoseTable = nullptr;
    m_PoseName[0] = '\0';
    m_AnimeFlags = 0;
    m_PoseSpeedRate = 0.0f;
    m_PoseFrameRate = 0.0f;
    m_MotionSpeed = 1.0f;
    m_MotionFrame = 0.0f;
    m_PoseBlend = 0.0f;
    std::memset(&reserved_4d0, 0, offsetof(UNITPARTS, m_Disp) + offsetof(UnitPartsDisp, pad_c) - offsetof(UNITPARTS, reserved_4d0));

    for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
        m_Disp.m_BlurWork[i].flags = 0;
        m_Disp.m_BlurWork[i].mtx = math::Mtx43::Identity();
        m_Disp.m_BlurWork[i].alpha = 0.0f;
        m_Disp.m_BlurWork[i].color = {};
        std::memset(m_Disp.m_BlurWork[i].blurColor, 0, sizeof(m_Disp.m_BlurWork[i].blurColor));
        m_Disp.m_BlurWork[i].pose = "";
        m_Disp.m_BlurWork[i].anime = "";
        m_Disp.m_BlurWork[i].pose2 = "";
        m_Disp.m_BlurWork[i].anime2 = "";
        m_Disp.m_BlurWork[i].frame = 0.0f;
        m_BlurModels[i].assign(nullptr);
    }

    m_BarrelBombHitLeft = 0.0f;
    m_BarrelBombHitRight = 0.0f;
    // FAKE: two overlapping memsets: the original clears 8 bytes from m_BaseRed on and 8 from m_Blue on.
    std::memset(&m_BaseRed, 0, offsetof(UNITPARTS, pad_9e8) - offsetof(UNITPARTS, m_BaseRed));
    std::memset(&m_Blue, 0, offsetof(UNITPARTS, pad_9ee) - offsetof(UNITPARTS, m_Blue));
    m_Model.assign(nullptr);
    m_DamageFlashTimer = 0.0f;
    m_EntryIndex = 0;
    // FAKE: cleared with memset: a float store would be joined with the next one.
    std::memset(&m_DangerSeFrame, 0, sizeof(m_DangerSeFrame));
    m_BarrelBombHitLeft = 50.0f;
    m_BarrelBombHitRight = 50.0f;
    m_SetupReady = false;
}

/** Empties `handle` before its constructor runs, which then stores nothing more. */
// FAKE: the original clears m_ScriptRes's serial before the two empty strings declared ahead of it.
inline util::HandleBase::NoInit ClearHandleFields(util::HandleBase& handle) {
    handle.m_Serial = 0;
    handle.m_Index = util::HANDLE_INDEX_NONE;
    handle.m_Type = util::HANDLE_TYPE_NONE;
    handle.m_Object = nullptr;
    return util::HandleBase::NoInit();
}

/** Clears the move, the handles and the events. */
// FAKE: always_inline: the original inlines it as the only call of a local function.
__attribute__((always_inline)) BTLUNIT::BTLUNIT()
    : HandlePtr(HANDLE_TYPE_WORLD), m_Move(), m_ScriptRes(ClearHandleFields(m_ScriptRes)), m_InitEventContext(nullptr), m_WaitEventContext(nullptr), m_WaitSubEventContext(nullptr), m_PhaseEventContext(nullptr), m_AttackEventContext(nullptr), m_AttackSubEventContext(nullptr), m_ConfusionEventContext(nullptr), m_DamageEventContext(nullptr), m_EntryEventContext(nullptr), m_CeilFallEventContext(nullptr), m_ActEndEventContext(nullptr), m_DataEventChildContext(nullptr) {}

/** Clears the link to the next part, the data and the name. */
// FAKE: always_inline: the original inlines it as the only call of a local function.
__attribute__((always_inline)) UNITPARTS::UNITPARTS() : HandlePtr(HANDLE_TYPE_WORLD), m_Move() {
    std::memset(&m_Next, 0, offsetof(UNITPARTS, pad_28) - offsetof(UNITPARTS, m_Next));
}

/** A slot of `pool` for a T, before its constructor runs. */
template <class T, u32 N, class Index>
inline T* AllocSlot(util::FastAllocBase<T, N, Index>& pool) {
    return static_cast<T*>(pool.Alloc());
}

/**
 * Puts a unit into the battle: makes it in a free place from its data, with its parts and models. Null when
 * every place is taken.
 */
BTLUNIT* BattleUnitEntry(data::ENTRYUNIT* entry) {
    s32 id;
    for (id = 0; id < UNIT_MAX; id++) {
        if (g_BattleWork->m_Units[id] == nullptr) {
            break;
        }
    }
    if (id == UNIT_MAX) {
        return nullptr;
    }

    BTLUNIT* unit = AllocSlot(g_UnitPool);
    std::memset(static_cast<void*>(unit), 0, sizeof(BTLUNIT));
    unit = new (unit) BTLUNIT();
    unit->clear();

    // FAKE: hides the value of `id`, so that the compiler keeps the test below, which is always true.
    FAKE_VALUE(id);
    if (id >= 0 && id < UNIT_MAX) {
        g_BattleWork->m_Units[id] = unit;
    }
    unit->m_Id = id;

    data::UNITFIXDATA* fix = data::g_UnitFixDataTable.Find(entry->m_Name);
    // FAKE: hides the value, so that the compiler keeps Find's tests for a null name and an empty table.
    FAKE_VALUE(fix);
    unit->m_FixData = fix;
    unit->m_DataTable = unit->m_FixData->m_DataTable;
    data::UNITDATA* ud0 = data::g_UnitDataTable.Find(unit->m_FixData->m_BasicParam);
    // FAKE: hides the value, so that the compiler keeps Find's tests for a null name and an empty table.
    FAKE_VALUE(ud0);
    unit->m_UnitData = ud0;
    unit->m_KindBase = unit->m_UnitData->m_Name;
    unit->m_DataKindId = unit->m_UnitData->m_KindId;
    unit->m_Kind = unit->m_UnitData->m_Name;
    unit->m_KindId = unit->m_UnitData->m_KindId;

    g_BattleWork->m_UIManager->getUI<ui::UIStatusIcon>();
    unit->m_StatusIconWork =
        static_cast<ui::StatusIconWork*>(g_BattleAllocator.Allocate(sizeof(ui::StatusIconWork), 0x20));
    new (unit->m_StatusIconWork) ui::StatusIconWork();
    unit->m_StatusChangeSerial = 0;
    for (s32 i = 0; i < STATUS_CHANGE_INFO_MAX; i++) {
        StatusChangeInfo& info = unit->m_StatusChangeInfo[i];
        info.m_Status = -1;
        std::memset(&info.m_Strength, 0, offsetof(StatusChangeInfo, m_Changed) - offsetof(StatusChangeInfo, m_Strength));
    }
    unit->m_PartyNumber = -1;

    unit->m_Belong = entry->m_Alliance;
    unit->m_Rank = unit->m_UnitData->m_Level;
    if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
        unit->m_Rank = static_cast<u8>(pouch::g_PouchData->level);
    }

    unit->m_MovePhase = entry->m_AttackPhase;
    unit->m_UnisonPhaseEvent.m_Func = UnitWork(0);
    unit->m_PhaseEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_PhaseEventContext);
    unit->m_WaitEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_WaitEventContext);
    unit->m_AttackEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_AttackEventContext);

    const math::Vec3 entryPos(entry->m_Position);
    unit->m_Position = entryPos;
    SetPositionKeep(unit->reserved_2e0, entry->m_Position.get_x(), entry->m_Position.get_y(),
                    entry->m_Position.get_z());
    const math::Vec3 homePos(entry->m_Position);
    unit->m_HomePosition = homePos;
    unit->m_BaseRotate = math::Vec3(0.0f, 0.0f, 0.0f);
    unit->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    unit->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    unit->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    unit->m_BaseScale = math::Vec3(1.0f, 1.0f, 1.0f);

    data::UNITDATA* ud = unit->m_UnitData;
    unit->m_RotateOffsetCenter.set_x(ud->m_RotateOffsetCenter.get_x());
    unit->m_RotateOffsetCenter.set_y(ud->m_RotateOffsetCenter.get_y());
    unit->m_RotateOffsetCenter.set_z(ud->m_RotateOffsetCenter.get_z());
    unit->m_PositionItemBaseOffset.set_x(ud->m_PositionItemBaseOffset.get_x());
    unit->m_PositionItemBaseOffset.set_y(ud->m_PositionItemBaseOffset.get_y());
    unit->m_PositionItemBaseOffset.set_z(ud->m_PositionItemBaseOffset.get_z());
    unit->m_BintaHitOffset.set_x(ud->m_BintaHitOffset.get_x());
    unit->m_BintaHitOffset.set_y(ud->m_BintaHitOffset.get_y());
    unit->m_BintaHitOffset.set_z(ud->m_BintaHitOffset.get_z());
    unit->m_KissHitOffset.set_x(ud->m_KissHitOffset.get_x());
    unit->m_KissHitOffset.set_y(ud->m_KissHitOffset.get_y());
    unit->m_KissHitOffset.set_z(ud->m_KissHitOffset.get_z());

    unit->m_BaseMaxHp = ud->m_MaxHp;
    unit->m_MaxHp = unit->m_BaseMaxHp;
    unit->m_Hp = ud->m_MaxHp;
    unit->m_BaseMaxFp = ud->m_MaxFp;
    unit->m_MaxFp = unit->m_BaseMaxFp;
    unit->m_Fp = ud->m_MaxFp;
    unit->m_StatusMg = 1.0f;
    unit->m_BaseStatusMg = 1.0f;
    unit->m_StatusFlags = 0;
    unit->m_ProtectId = -1;
    unit->m_Token = 0;
    unit->m_HpGaugeMode = HPGAUGE_MODE_TO;
    unit->m_HpGaugeFrom = unit->m_Hp;
    unit->m_HpGaugeTo = unit->m_Hp;
    unit->m_HpGaugeTimer = 0.0f;
    unit->m_HpGaugeDelayTimer = 0.0f;
    unit->m_HpGaugeTime = 20;
    unit->m_HpGaugeDelayTime = 50;
    unit->m_HpGaugeRateTo = static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp);
    unit->m_HpGaugeRateFrom = unit->m_HpGaugeRateTo;

    unit->m_Width = ud->m_Width;
    unit->m_Height = ud->m_Height;
    unit->m_StatusIconOffsetX = ud->m_StatusIconOffsetX;
    unit->m_StatusIconOffsetY = ud->m_StatusIconOffsetY;
    unit->m_HPGaugeOffsetX = ud->m_HpGaugeOffsetX;
    unit->m_HPGaugeOffsetY = ud->m_HpGaugeOffsetY;
    unit->m_CutBaseOffset.set_x(ud->m_CutBaseOffset.get_x());
    unit->m_CutBaseOffset.set_y(ud->m_CutBaseOffset.get_y());
    unit->m_CutBaseOffset.set_z(ud->m_CutBaseOffset.get_z());
    unit->m_CutWidth = ud->m_CutWidth;
    unit->m_CutHeight = ud->m_CutHeight;
    unit->m_StatusEffectOffset.set_x(ud->m_StatusEffectOffset.get_x());
    unit->m_StatusEffectOffset.set_y(ud->m_StatusEffectOffset.get_y());
    unit->m_StatusEffectOffset.set_z(ud->m_StatusEffectOffset.get_z());
    unit->m_SwallowParam = ud->m_SwallowParam;
    unit->m_SwallowAttribute = ud->m_SwallowAttribute;

    unit->clearAllStatus();

    unit->m_Attribute = unit->m_FixData->m_Attribute;
    unit->m_Regist = data::g_RegistTable.Find(unit->m_FixData->m_RegistStatus);
    unit->m_MaxMoveCount = 1;
    unit->m_MoveCount = 1;
    unit->m_MoveDirection = 0;
    unit->m_FaceDirection = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;

    for (s32 i = 0; i < 4; i++) {
        unit->m_UnitWork[i] = UnitWork(entry->m_UnitWork[i]);
    }

    s32 partCount = unit->m_FixData->m_PartsNum;
    const data::UNITPARTSFIXDATA* partsFixes = data::g_UnitPartsFixDataTable.Find(unit->m_FixData->m_Parts);
    UNITPARTS* prev = nullptr;
    s32 partIndex = 0;
    s32 left = partCount;
    void* partMem;
    UNITPARTS* parts;
    const data::UNITPARTSFIXDATA* pf;
    const data::UNITPARTSFIXDATA* partsFix;
    while (true) {
        partsFix = partsFixes;
        parts = AllocSlot(g_PartsPool);
        std::memset(static_cast<void*>(parts), 0, sizeof(UNITPARTS));
        parts = new (parts) UNITPARTS();
        parts->clear();

        if (prev != nullptr) {
            prev->m_Next = parts;
        }
        unit->m_PartsTable[partIndex++] = parts;
        parts->m_Data = partsFix;
        parts->m_Unit = unit;
        parts->m_Attribute = partsFix->m_Attribute;
        parts->m_CounterAttribute = partsFix->m_CounterAttribute;
        if (parts->m_Attribute & PARTSATTR_Body) {
            unit->m_TalkBodyId = partsFix->m_Id;
        }

        std::memcpy(parts->m_Defence, data::g_DefenceTable.Find(parts->m_Data->m_Defence), sizeof(parts->m_Defence));
        std::memcpy(parts->m_DefenceAttr, data::g_DefenceAttrTable.Find(parts->m_Data->m_DefenceAttr),
                    sizeof(parts->m_DefenceAttr));

        pf = parts->m_Data;
        parts->m_Width = pf->m_Width;
        parts->m_Height = pf->m_Height;
        parts->m_MoveDirection = 0;
        parts->m_ShadowScale = 1.0f;
        parts->m_FaceDirection = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;

        parts->m_OffsetPos.set_x(pf->m_PosOffset.get_x());
        parts->m_OffsetPos.set_y(pf->m_PosOffset.get_y());
        parts->m_OffsetPos.set_z(pf->m_PosOffset.get_z());
        parts->m_Rotate = math::Vec3();
        parts->m_RotateOffset = math::Vec3();
        parts->m_BaseRotate = math::Vec3();
        parts->m_BaseScale = math::Vec3(1.0f, 1.0f, 1.0f);
        parts->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        parts->m_HitBaseOffset.set_x(pf->m_HitOffset.get_x());
        parts->m_HitBaseOffset.set_y(pf->m_HitOffset.get_y());
        parts->m_HitBaseOffset.set_z(pf->m_HitOffset.get_z());
        parts->m_HitOffset = math::Vec3();
        parts->m_HitCursorBaseOffset.set_x(pf->m_HitCursorOffset.get_x());
        parts->m_HitCursorBaseOffset.set_y(pf->m_HitCursorOffset.get_y());
        parts->m_HitCursorBaseOffset.set_z(pf->m_HitCursorOffset.get_z());
        parts->m_HitCursorOffset = math::Vec3();

        parts->m_BaseRed = 0xff;
        parts->m_BaseGreen = 0xff;
        parts->m_BaseBlue = 0xff;
        parts->m_Alpha = 0xff;
        parts->m_HitSortOffset = entry->m_HitSortOffset;

        parts->m_PoseTable = data::g_PoseTable.Find(partsFix->m_PoseTable);
        parts->m_PoseName[0] = '\0';
        parts->m_Model.assign(nullptr);
        parts->m_PoseSpeedRate = 1.0f;
        parts->m_PoseFrameRate = 1.0f;
        parts->m_EntryIndex = -1;
        parts->reserved_4d0 = 0;
        parts->m_DispMode = 0;
        parts->m_Name = parts->m_Data->m_Name;
        parts->m_FirstDisp = true;

        prev = parts;
        // FAKE: tells the compiler that the loop ends in about 3 of 100 passes, a little less often than it guesses.
        if (__builtin_expect_with_probability(left <= 1, 0, 0.969)) {
            break;
        }
        left--;
        partsFixes++;
    }
    prev->m_Next = nullptr;

    const char* jumpSound = nullptr;
    if (unit->m_UnitData->m_JumpSound != nullptr && unit->m_UnitData->m_JumpSound[0] != '\0') {
        jumpSound = std::strcpy(unit->m_JumpSoundName, unit->m_UnitData->m_JumpSound);
    } else {
        unit->m_JumpSoundName[0] = '\0';
    }
    unit->m_JumpSound = jumpSound;

    const char* landSound = nullptr;
    if (unit->m_UnitData->m_LandSound != nullptr && unit->m_UnitData->m_LandSound[0] != '\0') {
        landSound = std::strcpy(unit->m_LandSoundName, unit->m_UnitData->m_LandSound);
    } else {
        unit->m_LandSoundName[0] = '\0';
    }
    unit->m_LandSound = landSound;
    if (unit->m_UnitData->m_TalkSound != nullptr && unit->m_UnitData->m_TalkSound[0] != '\0') {
        std::strcpy(unit->m_TalkSound, unit->m_UnitData->m_TalkSound);
    } else {
        unit->m_TalkSound[0] = '\0';
    }

    UNITPARTS* body = unit->findBodyParts();
    unit->m_TalkPose = FindPoseEntry(body, POSETYPE_TALK);
    unit->m_StayPose = FindPoseEntry(body, POSETYPE_STAY);
    unit->m_MoveColorLvTarget = 255.0f;
    unit->m_MoveColorLv = 255.0f;
    DispEntAnime(unit);

    unit->m_KindWork = nullptr;
    unit->m_KindWorkFree = nullptr;
    unit->setParamFromPouch();

    ud = unit->m_UnitData;
    const char* scriptFile = ud->m_ScriptFile;
    if (scriptFile != nullptr) {
        const char* scriptDir = ud->m_ScriptDir;
        res::PushCategory(res::RES_CATEGORY_BATTLE);
        char path[0x100];
        std::sprintf(path, "contents:/script/wld/btl/unit/%s/%s.bin", scriptDir, scriptFile);
        res::ResHandle loaded = res::g_ResManager->loadNow<res::ResScript>(path);
        res::g_ResManager->popCategory();
        unit->m_ScriptRes = loaded;
    }

    unit->m_InitEventContext.reset();
    const char* initEvent = unit->m_FixData->m_InitEvent;
    if (initEvent != nullptr && unit->m_ScriptRes.get() != nullptr && HasEventFunction(unit->m_ScriptRes, initEvent)) {
        union ContextSlot {
            as::ContextHandle h;
            ContextSlot() {}
            ~ContextSlot() {}
        };
        ContextSlot slot;
        const char* kind = unit->m_UnitData->m_ScriptName;
        const char* func = unit->m_FixData->m_InitEvent;
        // FAKE: hides the handle's address, so that the copy below reads the handle again after `m_BattleUnitId` is
        // set.
        as::ContextHandle* place = &slot.h;
        FAKE_VALUE(place);
        as::ContextHandle& ctx = slot.h;
        new (place) as::ContextHandle(
            RunUnitEvent(unit->m_ScriptRes, kind, unit->m_Id, "initialize", func, 0));
        ctx->m_BattleUnitId = unit->m_Id;
        unit->m_InitEventContext = ctx;
    }

    return unit;
}

void BTLUNIT::getStatus(s32 type, s32* turn, s32* power) {
    m_Status.get(type, turn, power);
}

s32 BTLUNIT::getDispStatus(s32 type) {
    s32 turn = 0;
    switch (type) {
    case STATUS_ALLERGY:
        turn = m_DispStatus.m_AllergyTurn;
        break;
    case STATUS_SLEEP:
        turn = m_DispStatus.m_SleepTurn;
        break;
    case STATUS_STAN:
        turn = m_DispStatus.m_StopTurn;
        break;
    case STATUS_GURUGURU:
        turn = m_DispStatus.m_GuruguruTurn;
        break;
    case STATUS_POISON:
        turn = m_DispStatus.m_PoisonTurn;
        break;
    case STATUS_CONFUSION:
        turn = m_DispStatus.m_ConfusionTurn;
        break;
    case STATUS_BIRIBIRI:
        turn = m_DispStatus.m_BiribiriTurn;
        break;
    case STATUS_DODGE:
        turn = m_DispStatus.m_DodgeTurn;
        break;
    case STATUS_FIRE:
        turn = m_DispStatus.m_FireTurn;
        break;
    case STATUS_FREEZE:
        turn = m_DispStatus.m_FreezeTurn;
        break;
    case STATUS_BIG:
        turn = m_DispStatus.m_SizeTurn > 0 ? m_DispStatus.m_SizeTurn : 0;
        break;
    case STATUS_SMALL:
        if (m_DispStatus.m_SizePower < 0) {
            turn = m_DispStatus.m_SizeTurn;
        }
        break;
    case STATUS_TUYOTUYO:
        if (m_DispStatus.m_AttackPower > 0) {
            turn = m_DispStatus.m_AttackTurn;
        }
        break;
    case STATUS_YOWAYOWA:
        if (m_DispStatus.m_AttackPower < 0) {
            turn = m_DispStatus.m_AttackTurn;
        }
        break;
    case STATUS_HARD:
        if (m_DispStatus.m_DefencePower > 0) {
            turn = m_DispStatus.m_DefenceTurn;
        }
        break;
    case STATUS_SOFT:
        if (m_DispStatus.m_DefencePower < 0) {
            turn = m_DispStatus.m_DefenceTurn;
        }
        break;
    case STATUS_CHARGE:
        turn = m_DispStatus.m_Charge;
        break;
    case STATUS_OVERTURN:
        turn = m_DispStatus.m_OverTurnCount;
        break;
    case STATUS_TRANS:
        turn = m_DispStatus.m_TransTurn;
        break;
    case STATUS_QUICK:
        turn = m_DispStatus.m_QuickTurn;
        break;
    case STATUS_SLOW:
        turn = m_DispStatus.m_SlowTurn;
        break;
    case STATUS_COUNTER:
        turn = m_DispStatus.m_CounterTurn;
        break;
    case STATUS_BOMB_COUNTER:
        turn = m_DispStatus.m_BombCounterTurn;
        break;
    case STATUS_REGENERATION_HP:
        turn = m_DispStatus.m_RegenerationHpTurn;
        break;
    case STATUS_REGENERATION_FP:
        turn = m_DispStatus.m_RegenerationFpTurn;
        break;
    case STATUS_NO_JUMP:
        if (m_KindId == UNITKIND_MARIO) {
            turn = g_BattleWork->m_MarioJumpDisableDisp;
        }
        break;
    case STATUS_NO_HAMMER:
        if (m_KindId == UNITKIND_MARIO) {
            turn = g_BattleWork->m_MarioHammerDisableDisp;
        }
        break;
    case STATUS_NO_WAZA:
        if (m_KindId == UNITKIND_PARTY) {
            turn = m_SkillDisableDisp;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        turn = m_DispStatus.m_MajinaiPowerUpTurn;
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (m_KindId == UNITKIND_MARIO) {
            turn = m_DispStatus.m_MajinaiDefenseUpTurn;
        }
        break;
    case STATUS_DEAD:
        if (m_KindId == UNITKIND_MARIO) {
            turn = m_DispStatus.m_KoTurn;
        }
        break;
    }
    return turn;
}

void BTLUNIT::getPrevStatus(s32 type, s32* turn, s32* power) {
    m_PrevStatus.get(type, turn, power);
}

/**
 * Works out how many acts the unit has this turn: twice as many while it is Fast, half as many
 * while it is Slow (a unit with one act gets it only after waiting). Does nothing while it acts or
 * once it has used one.
 */
void BTLUNIT::calcMoveCount() {
    if (m_Token & UNITTOKEN_ACT) {
        return;
    }
    if (m_ThisTurnMaxMoveCount <= 0 || m_ThisTurnMaxMoveCount != m_MoveCount) {
        return;
    }
    m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
    m_MoveCount = m_MaxMoveCount;
    if (m_Status.m_QuickTurn != 0) {
        m_MoveCount = m_MaxMoveCount << 1;
    }
    if (m_Status.m_SlowTurn != 0) {
        if (m_MoveCount > 1) {
            m_MoveCount = static_cast<u32>(m_MoveCount) >> 1;
        } else {
            s32 wait = m_MaxMoveCount < 1 ? 4 : 2;
            if (m_SlowWaitTurn >= wait) {
                m_MoveCount = 1;
                m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
            } else {
                m_MoveCount = 0;
                m_MultiItemState = UNIT_MOVE_STATE_DONE;
            }
        }
    }
    m_ThisTurnMaxMoveCount = m_MoveCount;
    if (m_MoveCount == 0) {
        m_MoveCount = 0;
        m_MultiItemState = UNIT_MOVE_STATE_DONE;
    }
}

bool BTLUNIT::setStatus(s32 type, s32 turn, s32 power) {
    switch (type) {
    case STATUS_ALLERGY:
        if (turn > 0) {
            m_Status.m_AllergyTurn = turn;
            break;
        }
        m_Status.m_AllergyTurn = 0;
        return false;
    case STATUS_SLEEP:
        m_Status.m_SleepTurn = turn;
        m_Status.m_SleepPower = 0;
        break;
    case STATUS_STAN:
        m_Status.m_StopTurn = turn;
        break;
    case STATUS_GURUGURU:
        m_Status.m_GuruguruTurn = turn;
        break;
    case STATUS_POISON:
        m_Status.m_PoisonTurn = turn;
        m_Status.m_PoisonPower = power;
        break;
    case STATUS_CONFUSION:
        m_Status.m_ConfusionTurn = turn;
        break;
    case STATUS_BIRIBIRI:
        m_Status.m_BiribiriTurn = turn;
        break;
    case STATUS_DODGE:
        m_Status.m_DodgeTurn = turn;
        break;
    case STATUS_FIRE:
        if (m_Status.m_FreezeTurn != 0) {
            m_Status.m_FreezeTurn = 0;
            return false;
        }
        m_Status.m_FireTurn = turn;
        break;
    case STATUS_FREEZE:
        if (m_Status.m_FireTurn != 0) {
            m_Status.m_FireTurn = 0;
            return false;
        }
        m_Status.m_FreezeTurn = turn;
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
        if (power != 0) {
            m_Status.m_SizeTurn = turn;
            m_Status.m_SizePower = power;
            break;
        }
        if (type == STATUS_BIG) {
            if (m_Status.m_SizePower < 0) {
                return false;
            }
        } else if (m_Status.m_SizePower > 0) {
            return false;
        }
        m_Status.m_SizeTurn = 0;
        m_Status.m_SizePower = 0;
        return false;
    case STATUS_TUYOTUYO:
        if (power != 0) {
            m_Status.m_AttackTurn = turn;
            m_Status.m_AttackPower = power;
            break;
        }
        if (m_Status.m_AttackPower < 0) {
            return false;
        }
        m_Status.m_AttackTurn = 0;
        m_Status.m_AttackPower = 0;
        return false;
    case STATUS_YOWAYOWA:
        if (power != 0) {
            m_Status.m_AttackTurn = turn;
            m_Status.m_AttackPower = power;
            break;
        }
        if (m_Status.m_AttackPower > 0) {
            return false;
        }
        m_Status.m_AttackTurn = 0;
        m_Status.m_AttackPower = 0;
        return false;
    case STATUS_HARD:
    case STATUS_SOFT:
        if (power > 0) {
            if (m_Status.m_DefencePower >= 0) {
                m_Status.m_DefenceTurn = turn;
                m_Status.m_DefencePower = power;
                break;
            }
        } else if (power != 0) {
            if (m_Status.m_DefencePower >= 1) {
                m_Status.m_DefenceTurn = 0;
                m_Status.m_DefencePower = 0;
                return false;
            }
            m_Status.m_DefenceTurn = turn;
            m_Status.m_DefencePower = power;
            break;
        } else if (type == STATUS_SOFT) {
            if (m_Status.m_DefencePower > 0) {
                return false;
            }
        } else if (m_Status.m_DefencePower < 0) {
            return false;
        }
        m_Status.m_DefenceTurn = 0;
        m_Status.m_DefencePower = 0;
        return false;
    case STATUS_CHARGE:
        m_Status.m_Charge += power;
        if (m_Status.m_Charge < 0) {
            m_Status.m_Charge = 0;
            return false;
        }
        if (m_Status.m_Charge > 99) {
            m_Status.m_Charge = 99;
        }
        break;
    case STATUS_OVERTURN:
        m_Status.m_OverTurnCount = turn;
        break;
    case STATUS_TRANS:
        m_Status.m_TransTurn = turn;
        break;
    case STATUS_QUICK:
        if (m_Status.m_SlowTurn > 0 && turn > 0) {
            m_Status.m_SlowTurn = 0;
            resetMoveCount();
            return false;
        }
        m_Status.m_QuickTurn = turn;
        calcMoveCount();
        break;
    case STATUS_SLOW:
        if (m_Status.m_QuickTurn > 0 && turn > 0) {
            m_Status.m_QuickTurn = 0;
            resetMoveCount();
            return false;
        }
        m_Status.m_SlowTurn = turn;
        calcMoveCount();
        break;
    case STATUS_COUNTER:
        if (turn > 0) {
            m_Status.m_CounterTurn = turn;
            break;
        }
        m_Status.m_CounterTurn = 0;
        return false;
    case STATUS_BOMB_COUNTER:
        m_Status.m_BombCounterTurn = turn;
        break;
    case STATUS_REGENERATION_HP:
        m_Status.m_RegenerationHpTurn = turn;
        m_Status.m_RegenerationHpPower = power;
        break;
    case STATUS_REGENERATION_FP:
        m_Status.m_RegenerationFpTurn = turn;
        m_Status.m_RegenerationFpPower = power;
        break;
    case STATUS_DEAD:
        m_Status.m_KoTurn = turn;
        break;
    }
    return true;
}

void BTLUNIT::resetMoveCount() {
    calcMoveCount();
}

/**
 * Shows status `type` on the unit for a turn, or until it is cleared with `keep`, without giving it the
 * status.
 */
void BTLUNIT::setDispStatus(s32 type, bool keep) {
    s32 turn = keep ? 99 : 1;
    s32 kind = m_KindId;
    switch (type) {
    case STATUS_ALLERGY:
        m_DispStatus.m_AllergyTurn = turn;
        break;
    case STATUS_SLEEP:
        m_DispStatus.m_SleepTurn = turn;
        break;
    case STATUS_STAN:
        m_DispStatus.m_StopTurn = turn;
        break;
    case STATUS_GURUGURU:
        m_DispStatus.m_GuruguruTurn = turn;
        break;
    case STATUS_POISON:
        m_DispStatus.m_PoisonTurn = turn;
        break;
    case STATUS_CONFUSION:
        m_DispStatus.m_ConfusionTurn = turn;
        break;
    case STATUS_BIRIBIRI:
        m_DispStatus.m_BiribiriTurn = turn;
        break;
    case STATUS_DODGE:
        m_DispStatus.m_DodgeTurn = turn;
        break;
    case STATUS_FIRE:
        m_DispStatus.m_FireTurn = turn;
        break;
    case STATUS_FREEZE:
        m_DispStatus.m_FreezeTurn = turn;
        break;
    case STATUS_BIG:
        m_DispStatus.m_SizeTurn = turn;
        break;
    case STATUS_SMALL:
        m_DispStatus.m_SizeTurn = -turn;
        break;
    case STATUS_TUYOTUYO:
        m_DispStatus.m_AttackTurn = turn;
        break;
    case STATUS_YOWAYOWA:
        m_DispStatus.m_AttackTurn = -turn;
        break;
    case STATUS_HARD:
        m_DispStatus.m_DefenceTurn = turn;
        break;
    case STATUS_SOFT:
        m_DispStatus.m_DefenceTurn = -turn;
        break;
    case STATUS_TRANS:
        m_DispStatus.m_TransTurn = turn;
        break;
    case STATUS_QUICK:
        m_DispStatus.m_QuickTurn = turn;
        break;
    case STATUS_SLOW:
        m_DispStatus.m_SlowTurn = turn;
        break;
    case STATUS_COUNTER:
        m_DispStatus.m_CounterTurn = turn;
        break;
    case STATUS_REGENERATION_HP:
        m_DispStatus.m_RegenerationHpTurn = turn;
        break;
    case STATUS_REGENERATION_FP:
        m_DispStatus.m_RegenerationFpTurn = turn;
        break;
    case STATUS_NO_JUMP:
        if (kind == UNITKIND_MARIO) {
            g_BattleWork->m_MarioJumpDisableDisp = turn;
        }
        break;
    case STATUS_NO_HAMMER:
        if (kind == UNITKIND_MARIO) {
            g_BattleWork->m_MarioHammerDisableDisp = turn;
        }
        break;
    case STATUS_NO_WAZA:
        if (kind == UNITKIND_PARTY) {
            m_SkillDisableDisp = turn;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        if (kind == UNITKIND_MARIO) {
            m_DispStatus.m_MajinaiPowerUpTurn = turn;
        }
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (kind == UNITKIND_MARIO) {
            m_DispStatus.m_MajinaiDefenseUpTurn = turn;
        }
        break;
    }
}

/** Ends the show of status `type`. */
void BTLUNIT::clearDispStatus(s32 type) {
    switch (type) {
    case STATUS_ALLERGY:
        m_DispStatus.m_AllergyTurn = 0;
        break;
    case STATUS_SLEEP:
        m_DispStatus.m_SleepTurn = 0;
        break;
    case STATUS_STAN:
        m_DispStatus.m_StopTurn = 0;
        break;
    case STATUS_GURUGURU:
        m_DispStatus.m_GuruguruTurn = 0;
        break;
    case STATUS_POISON:
        m_DispStatus.m_PoisonTurn = 0;
        break;
    case STATUS_CONFUSION:
        m_DispStatus.m_ConfusionTurn = 0;
        break;
    case STATUS_BIRIBIRI:
        m_DispStatus.m_BiribiriTurn = 0;
        break;
    case STATUS_DODGE:
        m_DispStatus.m_DodgeTurn = 0;
        break;
    case STATUS_FIRE:
        m_DispStatus.m_FireTurn = 0;
        break;
    case STATUS_FREEZE:
        m_DispStatus.m_FreezeTurn = 0;
        break;
    case STATUS_BIG:
    case STATUS_SMALL:
        m_DispStatus.m_SizeTurn = 0;
        break;
    case STATUS_TUYOTUYO:
    case STATUS_YOWAYOWA:
        m_DispStatus.m_AttackTurn = 0;
        break;
    case STATUS_HARD:
    case STATUS_SOFT:
        m_DispStatus.m_DefenceTurn = 0;
        break;
    case STATUS_CHARGE:
        m_DispStatus.m_Charge = 0;
        break;
    case STATUS_OVERTURN:
        m_DispStatus.m_OverTurnCount = 0;
        break;
    case STATUS_TRANS:
        m_DispStatus.m_TransTurn = 0;
        break;
    case STATUS_QUICK:
        m_DispStatus.m_QuickTurn = 0;
        break;
    case STATUS_SLOW:
        m_DispStatus.m_SlowTurn = 0;
        break;
    case STATUS_COUNTER:
        m_DispStatus.m_CounterTurn = 0;
        break;
    case STATUS_BOMB_COUNTER:
        m_DispStatus.m_BombCounterTurn = 0;
        break;
    case STATUS_REGENERATION_HP:
        m_DispStatus.m_RegenerationHpTurn = 0;
        break;
    case STATUS_REGENERATION_FP:
        m_DispStatus.m_RegenerationFpTurn = 0;
        break;
    case STATUS_NO_JUMP:
        if (m_KindId == UNITKIND_MARIO) {
            g_BattleWork->m_MarioJumpDisableDisp = 0;
        }
        break;
    case STATUS_NO_HAMMER:
        if (m_KindId == UNITKIND_MARIO) {
            g_BattleWork->m_MarioHammerDisableDisp = 0;
        }
        break;
    case STATUS_NO_WAZA:
        if (m_KindId == UNITKIND_PARTY) {
            m_SkillDisableDisp = 0;
        }
        break;
    case STATUS_MAJINAI_POWERUP:
        if (m_KindId == UNITKIND_MARIO) {
            m_DispStatus.m_MajinaiPowerUpTurn = 0;
        }
        break;
    case STATUS_MAJINAI_DEFENSEUP:
        if (m_KindId == UNITKIND_MARIO) {
            m_DispStatus.m_MajinaiDefenseUpTurn = 0;
        }
        break;
    case STATUS_DEAD:
        m_DispStatus.m_KoTurn = 0;
        break;
    }
}

bool BTLUNIT::checkStatus(s32 type) {
    s32 turn;
    s32 power;
    getStatus(type, &turn, &power);
    if (turn != 0) {
        return true;
    }
    if (type == STATUS_BIRIBIRI && m_BadgeBiribiri != 0) {
        return true;
    }
    return false;
}

/** Whether any status is shown on the unit. */
bool BTLUNIT::isDispStatus() {
    s32 count = 0;
    count += m_DispStatus.m_SleepTurn;
    count += m_DispStatus.m_StopTurn;
    count += m_DispStatus.m_GuruguruTurn;
    count += m_DispStatus.m_PoisonTurn;
    count += m_DispStatus.m_ConfusionTurn;
    count += m_DispStatus.m_BiribiriTurn;
    count += m_DispStatus.m_DodgeTurn;
    count += m_DispStatus.m_FireTurn;
    count += m_DispStatus.m_FreezeTurn;
    count += m_DispStatus.m_SizeTurn > 0 ? m_DispStatus.m_SizeTurn : 0;
    count -= m_DispStatus.m_SizePower < 0 ? m_DispStatus.m_SizeTurn : 0;
    count += m_DispStatus.m_AttackPower > 0 ? m_DispStatus.m_AttackTurn : 0;
    count -= m_DispStatus.m_AttackPower < 0 ? m_DispStatus.m_AttackTurn : 0;
    count += m_DispStatus.m_DefencePower > 0 ? m_DispStatus.m_DefenceTurn : 0;
    count -= m_DispStatus.m_DefencePower < 0 ? m_DispStatus.m_DefenceTurn : 0;
    count += m_DispStatus.m_QuickTurn;
    count += m_DispStatus.m_SlowTurn;
    count += m_DispStatus.m_Charge;
    count += m_DispStatus.m_AllergyTurn;
    count += m_DispStatus.m_OverTurnCount;
    count += m_DispStatus.m_TransTurn;
    count += m_DispStatus.m_CounterTurn;
    count += m_DispStatus.m_BombCounterTurn;
    count += m_DispStatus.m_RegenerationHpTurn;
    count += m_DispStatus.m_RegenerationFpTurn;
    if (m_KindId == UNITKIND_MARIO) {
        count += g_BattleWork->m_MarioJumpDisableDisp;
        count += g_BattleWork->m_MarioHammerDisableDisp;
    }
    if (m_KindId == UNITKIND_PARTY) {
        count += m_SkillDisableDisp;
    }
    count += m_DispStatus.m_KoTurn;
    return count != 0;
}

s64 BTLUNIT::getData(s32 index) {
    const data::BATTLEDATA* entry = m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data.getPointer();
            }
        }
    }
    return 0;
}

void BTLUNIT::changePose(const char* pose) {
    ChangePose(getBodyParts(), pose, 0.0f, ANIME_FLAGS_SET_POSE, false);
}

void BTLUNIT::enableSoundSignal() {
    getBodyParts()->m_SoundSignalDisabled = false;
}

void BTLUNIT::disableSoundSignal() {
    getBodyParts()->m_SoundSignalDisabled = true;
}

/** Plays the pose the body has for situation `type` (POSETYPE_*). */
void BTLUNIT::changePoseType(s32 type) {
    getBodyParts()->changePoseType(type);
}

void UNITPARTS::changePoseType(s32 type) {
    const char* pose = FindPoseEntry(this, type);
    if (pose == nullptr) {
        return;
    }
    ChangePose(this, pose, 0.0f, ANIME_FLAGS_SET_POSE, false, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= disp::BTL_ANMFLG_BURNED;
    }
}

void UNITPARTS::changePoseTypeForce(s32 type) {
    const char* pose = FindPoseUnchecked(this, type);
    ChangePose(this, pose, 0.0f, ANIME_FLAGS_SET_POSE | disp::BTL_ANMFLG_FORCE_POSE_CHANGE, true, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= disp::BTL_ANMFLG_BURNED;
    }
}

/** Plays the pose the part has for situation `type` from the start, and keeps it. */
void UNITPARTS::changePoseTypeForceHold(s32 type) {
    const char* pose = FindPoseUnchecked(this, type);
    ChangePose(this, pose, 0.0f, ANIME_FLAGS_SET_POSE | disp::BTL_ANMFLG_FORCE_POSE_CHANGE, true, IsDamagePose(type));
    if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
        m_AnimeFlags |= disp::BTL_ANMFLG_BURNED;
    }
    m_AnimeFlags |= ANIME_FLAG_NO_SOUND_SIGNAL;
}

void ChangeStayPose(u32 id) {
    BTLUNIT* unit = g_BattleWork->m_Units[id];
    UNITPARTS* p = unit->getParts(unit->m_TalkBodyId);
    const char* pose = unit->m_StayPose;
    if (pose != nullptr && pose[0] != '\0') {
        if (unit->m_AnimeAutoBlendEnabled) {
            p->changePoseAutoBlend(pose, false);
            return;
        }
        ChangePose(p, pose, 0.0f, ANIME_FLAGS_SET_POSE, false);
    }
}

/** Mario's unit (side 0), who pays the partner's FP. */
static inline BTLUNIT* GetFpPayer(BTLUNIT* unit) {
    if (unit->m_KindId != UNITKIND_PARTY) {
        return unit;
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* mario = g_BattleWork->m_Units[i];
        if (mario != nullptr && mario->m_KindId == UNITKIND_MARIO && mario->m_Belong == BTL_BELONG_PLAYER) {
            return mario;
        }
    }
    // FAKE: hides the null, so that the compiler keeps the case of no Mario, although it would crash;
    // volatile, so that callers in other files do not take getFp and getMaxFp for functions that only read.
    BTLUNIT* none = nullptr;
    FAKE_VALUE_VOLATILE(none);
    return none;
}

s32 BTLUNIT::getFp() {
    return GetFpPayer(this)->m_Fp;
}

/** The most FP of the one who pays for the unit (Mario for a partner). */
s32 BTLUNIT::getMaxFp() {
    return GetFpPayer(this)->m_MaxFp;
}

void BTLUNIT::changeDefaultPose() {
    UNITPARTS* p = findBodyParts();
    if (!(m_StatusFlags & (STATUSFLAG_PINCH | STATUSFLAG_DANGER)) && !(m_Attribute & UNITATTR_Corpse) &&
        m_Status.m_KoTurn == 0 && m_Status.m_StopTurn == 0 && m_Status.m_FreezeTurn == 0 &&
        m_Status.m_SleepTurn == 0 && m_Status.m_PoisonTurn == 0 && m_Status.m_ConfusionTurn == 0 &&
        m_Status.m_GuruguruTurn == 0) {
        const char* pose = FindPoseEntry(p, POSETYPE_COMMAND);
        if (pose != nullptr) {
            strcpy(p->m_PoseName, pose);
            p->m_Unit->m_AnimeAutoBlend = false;
            p->m_Unit->m_AnimeAutoBlendCount = 0;
            p->m_PoseBlend = 0.0f;
            p->m_PoseSpeedRate = 1.0f;
            p->m_PoseFrameRate = 1.0f;
            p->m_MotionSpeed = 1.0f;
            p->m_MotionFrame = 0.0f;
            p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_POSE_MASK) | ANIME_FLAGS_SET_POSE;
        }
        p->m_AnimeFlags |= disp::BTL_ANMFLG_COMMAND;
    } else {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_TABLE_MASK) | disp::BTL_ANMFLG_CHANGE_TRG;
        p->m_MotionSpeed = 1.0f;
    }
}

void UNITPARTS::getPosition(f32* x, f32* y, f32* z) {
    if (m_Attribute & PARTSATTR_Independence) {
        *x = m_Position.get_x();
        *y = m_Position.get_y();
        *z = m_Position.get_z();
        return;
    }
    BTLUNIT* unit = m_Unit;
    f32 ux = unit->m_Position.get_x();
    f32 uy = unit->m_Position.get_y();
    f32 uz = unit->m_Position.get_z();
    f32 ox = m_OffsetPos.get_x();
    f32 oy = m_OffsetPos.get_y();
    f32 oz = m_OffsetPos.get_z();
    *x = ux + ox * unit->m_FaceDirection;
    *y = uy + oy;
    *z = uz + oz;
}

void UNITPARTS::setMoveTargetPosition(f32 x, f32 y, f32 z) {
    if (y != static_cast<f32>(Same)) {
        m_MoveTargetPosition.set_y(y);
    }
    if (x != static_cast<f32>(Same)) {
        m_MoveTargetPosition.set_x(x);
    }
    if (z != static_cast<f32>(Same)) {
        m_MoveTargetPosition.set_z(z);
    }
}

/** The part's place: its own when it is independent, else from its unit's place and its offset. */
// FAKE: a copy of UNITPARTS::getPosition as a plain function, for the status effects: they call it for a part that
// may be null, and the compiler drops that case for a member function. See docs/FAKES.md.
void LoadPartsPosition(UNITPARTS* parts, f32* x, f32* y, f32* z) {
    if (parts->m_Attribute & PARTSATTR_Independence) {
        *x = parts->m_Position.get_x();
        *y = parts->m_Position.get_y();
        *z = parts->m_Position.get_z();
        return;
    }
    BTLUNIT* unit = parts->m_Unit;
    f32 ux = unit->m_Position.get_x();
    f32 uy = unit->m_Position.get_y();
    f32 uz = unit->m_Position.get_z();
    f32 ox = parts->m_OffsetPos.get_x();
    f32 oy = parts->m_OffsetPos.get_y();
    f32 oz = parts->m_OffsetPos.get_z();
    *x = ux + ox * unit->m_FaceDirection;
    *y = uy + oy;
    *z = uz + oz;
}

// FAKE: in this file, away from its only caller (ZakogunExtMain3, the X-Naut horde's third formation), so that it is
// inlined there only when the program is linked. The original has no function of its own for it.
void LoadDispOffset(const BTLUNIT* unit, f32* x, f32* y, f32* z) {
    if (unit == nullptr) {
        *x = 0.0f;
        *y = 0.0f;
        *z = 0.0f;
        return;
    }
    if (*x != POSITION_KEEP) {
        *x = unit->m_DispOffset.get_x();
    }
    if (*y != POSITION_KEEP) {
        *y = unit->m_DispOffset.get_y();
    }
    if (*z != POSITION_KEEP) {
        *z = unit->m_DispOffset.get_z();
    }
}

bool UNITPARTS::getModelPosition(f32* x, f32* y, f32* z) {
    if (Model* model = m_Model.get()) {
        if (ModelPlacement* placement = model->m_Placement) {
            f32 px = placement->m_Position.get_x();
            f32 py = placement->m_Position.get_y();
            f32 pz = placement->m_Position.get_z();
            *x = px / ui::g_DispScale;
            *y = py / ui::g_DispScale;
            *z = pz / ui::g_DispScale;
            return true;
        }
    }
    return false;
}

void UNITPARTS::setBakeFadeSrcTexture(const char* material, const char* texture) {
    Model* model = m_Model.get();
    if (model != nullptr) {
        model->setBakeFadeSrcTexture(material, texture);
    }
}

/** Sets the texture the baked light of `material` fades to. */
void UNITPARTS::setBakeFadeDstTexture(const char* material, const char* texture) {
    Model* model = m_Model.get();
    if (model != nullptr) {
        model->setBakeFadeDstTexture(material, texture);
    }
}

BTLUNIT::~BTLUNIT() {}

/** Stops the unit's damage, waiting and attack events to make room for a phase event. */
void BTLUNIT::phaseEventStartDeclare() {
    StopEvent(m_DamageEventContext);
    StopEvent(m_WaitEventContext);
    StopEvent(m_AttackEventContext);
}

/** Starts the unit's waiting event again, and returns the script that runs it. */
as::ContextHandle BTLUNIT::startWaitEvent() {
    StopEvent(m_WaitEventContext);
    as::ContextHandle handle =
        RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "wait",
                     m_WaitEvent.m_Func.getEventFuncName(), 0);
    handle->m_BattleUnitId = m_Id;
    m_WaitEventContext = handle;
    as::ContextHandle result;
    result = handle;
    return result;
}

/**
 * Starts `func` of the unit's script as a second waiting event, and returns the script that runs
 * it.
 */
as::ContextHandle BTLUNIT::startWaitSubEvent(const char* func) {
    StopEvent(m_WaitSubEventContext);
    as::ContextHandle handle = RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "wait_sub", func, 0);
    handle->m_BattleUnitId = m_Id;
    m_WaitSubEventContext = handle;
    as::ContextHandle result;
    result = handle;
    return result;
}

void BTLUNIT::stopAllEvents() {
    StopEvent(m_InitEventContext);
    StopEvent(m_WaitEventContext);
    StopEvent(m_WaitSubEventContext);
    StopEvent(m_PhaseEventContext);
    StopEvent(m_AttackEventContext);
    StopEvent(m_AttackSubEventContext);
    StopEvent(m_ConfusionEventContext);
    StopEvent(m_DamageEventContext);
    StopEvent(m_EntryEventContext);
    StopEvent(m_CeilFallEventContext);
    StopEvent(m_ActEndEventContext);
    StopEvent(m_DataEventChildContext);
}

void BTLUNIT::equipItems(u32 flags, const char* item, bool fromPouch) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (flags & EQUIP_CLEAR) {
        for (s32* count = &m_BadgePinchDeLucky; count != reinterpret_cast<s32*>(&m_PossessionItem); count++) {
            *count = 0;
        }
    }
    if (m_Kind == "UNITKIND_NPC_SYSTEM") {
        return;
    }
    if (flags & (EQUIP_MARIO | EQUIP_PARTY)) {
        flags &= ~EQUIP_CLEAR;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            equipItem(flags, pouch->equipBadges[i].c_str());
        }
    } else {
        equipItem(flags, item);
    }
    reviseHpFp(fromPouch);
}

void BTLUNIT::equipItem(u32 flags, std::string item) {
    if (item == "ITEM_NULL") {
        return;
    }
    if (item == "ITEM_BADGE_COIN_MODORU") {
        m_BadgeCoinModoru++;
        return;
    }
    if (item == "ITEM_BADGE_AC_EASY") {
        m_BadgeAcEasy++;
        return;
    }
    if (item == "ITEM_BADGE_AC_DIFFICULT") {
        m_BadgeAcDifficult++;
        return;
    }
    if (!(flags & EQUIP_PARTY)) {
        if (item == "ITEM_BADGE_TOGE_WO_GUARD") {
            m_BadgeTogeWoGuard++;
            return;
        }
        if (item == "ITEM_BADGE_ICENO_CHIKARA") {
            m_BadgeIcenoChikara++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY") {
            m_BadgePinchDeLucky++;
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY") {
            m_BadgeTamaNiLucky++;
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY") {
            m_BadgeKekkouLucky++;
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO") {
            m_BadgeNiceDeBougyo++;
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS") {
            m_BadgePowerPlus++;
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA") {
            m_BadgeMorohaNoYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA") {
            m_BadgeIchikaBachika++;
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER") {
            m_BadgeKikenDePower++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU") {
            m_BadgePinchDeGanbaru++;
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA") {
            m_BadgeNamakuraYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_2BAI_DAMAGE") {
            m_Badge2baiDamage++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU") {
            m_BadgePinchDeMamoru++;
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS") {
            m_BadgeBougyoPlus++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART") {
            m_BadgeHappyHeart++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_FLOWER") {
            m_BadgeHappyFlower++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_GAESHI") {
            m_BadgeDamageGaeshi++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU") {
            m_BadgeHeartFueru++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_FUERU") {
            m_BadgeFlowerFueru++;
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI") {
            m_BadgeItumoGenki++;
            return;
        }
        if (item == "ITEM_BADGE_BIRIBIRI") {
            m_BadgeBiribiri++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER") {
            m_BadgeDamageFlower++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU") {
            m_HeartSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU") {
            m_FlowerSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_CHARGE") {
            m_BadgeCharge++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE") {
            m_BadgeSuperCharge++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU") {
            m_BadgeFlowerSetuyaku++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL") {
            m_BadgeSuperAppeal++;
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY") {
            m_BadgeNanikaLucky++;
            return;
        }
    }
    if (!(flags & EQUIP_MARIO)) {
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY_P") {
            m_BadgePinchDeLucky++;
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY_P") {
            m_BadgeTamaNiLucky++;
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY_P") {
            m_BadgeKekkouLucky++;
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO_P") {
            m_BadgeNiceDeBougyo++;
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA_P") {
            m_BadgeIchikaBachika++;
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS_P") {
            m_BadgePowerPlus++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU_P") {
            m_BadgePinchDeGanbaru++;
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS_P") {
            m_BadgeBougyoPlus++;
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA_P") {
            m_BadgeNamakuraYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER_P") {
            m_BadgeDamageFlower++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU_P") {
            m_HeartSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU_P") {
            m_FlowerSuitoruPoint++;
            return;
        }
        if (item == "ITEM_BADGE_CHARGE_P") {
            m_BadgeCharge++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE_P") {
            m_BadgeSuperCharge++;
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART_P") {
            m_BadgeHappyHeart++;
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU_P") {
            m_BadgeHeartFueru++;
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU_P") {
            m_BadgePinchDeMamoru++;
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER_P") {
            m_BadgeKikenDePower++;
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA_P") {
            m_BadgeMorohaNoYaiba++;
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU_P") {
            m_BadgeFlowerSetuyaku++;
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI_P") {
            m_BadgeItumoGenki++;
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL_P") {
            m_BadgeSuperAppeal++;
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY_P") {
            m_BadgeNanikaLucky++;
            return;
        }
    } else {
        if (item == "ITEM_BADGE_2KAI_ITEM") {
            m_Badge2kaiItem++;
            if (m_Badge2kaiItem >= 2 && m_Badge3kaiItem == 0) {
                m_Badge3kaiItem = 1;
            }
            return;
        }
        if (item == "ITEM_BADGE_3KAI_ITEM") {
            m_Badge3kaiItem++;
            return;
        }
        if (item == "ITEM_BADGE_JUMP_ONLY") {
            m_BadgeJumpOnly++;
            return;
        }
        if (item == "ITEM_BADGE_HAMMER_ONLY") {
            m_BadgeHammerOnly++;
            return;
        }
    }
    if (flags & EQUIP_PARTY) {
        if (item == "ITEM_BADGE_2KAI_ITEM_P") {
            m_Badge2kaiItem++;
            if (m_Badge2kaiItem >= 2 && m_Badge3kaiItem == 0) {
                m_Badge3kaiItem = 1;
            }
        }
    }
}

/** The badge `item` taken off again (see BTLUNIT::equipItem). */
static void UnequipItem(BTLUNIT* unit, u32 flags, std::string item) {
    if (item == "ITEM_NULL") {
        return;
    }
    if (item == "ITEM_BADGE_COIN_MODORU") {
        if (unit->m_BadgeCoinModoru != 0) {
            unit->m_BadgeCoinModoru--;
        }
        return;
    }
    if (item == "ITEM_BADGE_AC_EASY") {
        if (unit->m_BadgeAcEasy != 0) {
            unit->m_BadgeAcEasy--;
        }
        return;
    }
    if (item == "ITEM_BADGE_AC_DIFFICULT") {
        if (unit->m_BadgeAcDifficult != 0) {
            unit->m_BadgeAcDifficult--;
        }
        return;
    }
    if (!(flags & EQUIP_PARTY)) {
        if (item == "ITEM_BADGE_TOGE_WO_GUARD") {
            if (unit->m_BadgeTogeWoGuard != 0) {
                unit->m_BadgeTogeWoGuard--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ICENO_CHIKARA") {
            if (unit->m_BadgeIcenoChikara != 0) {
                unit->m_BadgeIcenoChikara--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY") {
            if (unit->m_BadgePinchDeLucky != 0) {
                unit->m_BadgePinchDeLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY") {
            if (unit->m_BadgeTamaNiLucky != 0) {
                unit->m_BadgeTamaNiLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY") {
            if (unit->m_BadgeKekkouLucky != 0) {
                unit->m_BadgeKekkouLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO") {
            if (unit->m_BadgeNiceDeBougyo != 0) {
                unit->m_BadgeNiceDeBougyo--;
            }
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS") {
            if (unit->m_BadgePowerPlus != 0) {
                unit->m_BadgePowerPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA") {
            if (unit->m_BadgeMorohaNoYaiba != 0) {
                unit->m_BadgeMorohaNoYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA") {
            if (unit->m_BadgeIchikaBachika != 0) {
                unit->m_BadgeIchikaBachika--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER") {
            if (unit->m_BadgeKikenDePower != 0) {
                unit->m_BadgeKikenDePower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU") {
            if (unit->m_BadgePinchDeGanbaru != 0) {
                unit->m_BadgePinchDeGanbaru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA") {
            if (unit->m_BadgeNamakuraYaiba != 0) {
                unit->m_BadgeNamakuraYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_2BAI_DAMAGE") {
            if (unit->m_Badge2baiDamage != 0) {
                unit->m_Badge2baiDamage--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU") {
            if (unit->m_BadgePinchDeMamoru != 0) {
                unit->m_BadgePinchDeMamoru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS") {
            if (unit->m_BadgeBougyoPlus != 0) {
                unit->m_BadgeBougyoPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART") {
            if (unit->m_BadgeHappyHeart != 0) {
                unit->m_BadgeHappyHeart--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_FLOWER") {
            if (unit->m_BadgeHappyFlower != 0) {
                unit->m_BadgeHappyFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_GAESHI") {
            if (unit->m_BadgeDamageGaeshi != 0) {
                unit->m_BadgeDamageGaeshi--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU") {
            if (unit->m_BadgeHeartFueru != 0) {
                unit->m_BadgeHeartFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_FUERU") {
            if (unit->m_BadgeFlowerFueru != 0) {
                unit->m_BadgeFlowerFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI") {
            if (unit->m_BadgeItumoGenki != 0) {
                unit->m_BadgeItumoGenki--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BIRIBIRI") {
            if (unit->m_BadgeBiribiri != 0) {
                unit->m_BadgeBiribiri--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER") {
            if (unit->m_BadgeDamageFlower != 0) {
                unit->m_BadgeDamageFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU") {
            if (unit->m_HeartSuitoruPoint != 0) {
                unit->m_HeartSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU") {
            if (unit->m_FlowerSuitoruPoint != 0) {
                unit->m_FlowerSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_CHARGE") {
            if (unit->m_BadgeCharge != 0) {
                unit->m_BadgeCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE") {
            if (unit->m_BadgeSuperCharge != 0) {
                unit->m_BadgeSuperCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU") {
            if (unit->m_BadgeFlowerSetuyaku != 0) {
                unit->m_BadgeFlowerSetuyaku--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL") {
            if (unit->m_BadgeSuperAppeal != 0) {
                unit->m_BadgeSuperAppeal--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY") {
            if (unit->m_BadgeNanikaLucky != 0) {
                unit->m_BadgeNanikaLucky--;
            }
            return;
        }
    }
    if (!(flags & EQUIP_MARIO)) {
        if (item == "ITEM_BADGE_PINCH_DE_LUCKY_P") {
            if (unit->m_BadgePinchDeLucky != 0) {
                unit->m_BadgePinchDeLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_TAMA_NI_LUCKY_P") {
            if (unit->m_BadgeTamaNiLucky != 0) {
                unit->m_BadgeTamaNiLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KEKKOU_LUCKY_P") {
            if (unit->m_BadgeKekkouLucky != 0) {
                unit->m_BadgeKekkouLucky--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NICE_DE_BOUGYO_P") {
            if (unit->m_BadgeNiceDeBougyo != 0) {
                unit->m_BadgeNiceDeBougyo--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITI_KA_BATI_KA_P") {
            if (unit->m_BadgeIchikaBachika != 0) {
                unit->m_BadgeIchikaBachika--;
            }
            return;
        }
        if (item == "ITEM_BADGE_POWER_PLUS_P") {
            if (unit->m_BadgePowerPlus != 0) {
                unit->m_BadgePowerPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_GANBARU_P") {
            if (unit->m_BadgePinchDeGanbaru != 0) {
                unit->m_BadgePinchDeGanbaru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_BOUGYO_PLUS_P") {
            if (unit->m_BadgeBougyoPlus != 0) {
                unit->m_BadgeBougyoPlus--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NAMAKURA_YAIBA_P") {
            if (unit->m_BadgeNamakuraYaiba != 0) {
                unit->m_BadgeNamakuraYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_DAMAGE_FLOWER_P") {
            if (unit->m_BadgeDamageFlower != 0) {
                unit->m_BadgeDamageFlower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_SUITORU_P") {
            if (unit->m_HeartSuitoruPoint != 0) {
                unit->m_HeartSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SUITORU_P") {
            if (unit->m_FlowerSuitoruPoint != 0) {
                unit->m_FlowerSuitoruPoint--;
            }
            return;
        }
        if (item == "ITEM_BADGE_CHARGE_P") {
            if (unit->m_BadgeCharge != 0) {
                unit->m_BadgeCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_CHARGE_P") {
            if (unit->m_BadgeSuperCharge != 0) {
                unit->m_BadgeSuperCharge--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAPPY_HEART_P") {
            if (unit->m_BadgeHappyHeart != 0) {
                unit->m_BadgeHappyHeart--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HEART_FUERU_P") {
            if (unit->m_BadgeHeartFueru != 0) {
                unit->m_BadgeHeartFueru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_PINCH_DE_MAMORU_P") {
            if (unit->m_BadgePinchDeMamoru != 0) {
                unit->m_BadgePinchDeMamoru--;
            }
            return;
        }
        if (item == "ITEM_BADGE_KIKEN_DE_POWER_P") {
            if (unit->m_BadgeKikenDePower != 0) {
                unit->m_BadgeKikenDePower--;
            }
            return;
        }
        if (item == "ITEM_BADGE_MOROHA_NO_YAIBA_P") {
            if (unit->m_BadgeMorohaNoYaiba != 0) {
                unit->m_BadgeMorohaNoYaiba--;
            }
            return;
        }
        if (item == "ITEM_BADGE_FLOWER_SETUYAKU_P") {
            if (unit->m_BadgeFlowerSetuyaku != 0) {
                unit->m_BadgeFlowerSetuyaku--;
            }
            return;
        }
        if (item == "ITEM_BADGE_ITUMO_GENKI_P") {
            if (unit->m_BadgeItumoGenki != 0) {
                unit->m_BadgeItumoGenki--;
            }
            return;
        }
        if (item == "ITEM_BADGE_SUPER_APPEAL_P") {
            if (unit->m_BadgeSuperAppeal != 0) {
                unit->m_BadgeSuperAppeal--;
            }
            return;
        }
        if (item == "ITEM_BADGE_NANIKA_LUCKY_P") {
            if (unit->m_BadgeNanikaLucky != 0) {
                unit->m_BadgeNanikaLucky--;
            }
            return;
        }
    } else {
        if (item == "ITEM_BADGE_2KAI_ITEM") {
            if (unit->m_Badge2kaiItem == 0 || --unit->m_Badge2kaiItem < 2) {
                if (unit->m_Badge3kaiItem != 0) {
                    unit->m_Badge3kaiItem--;
                }
            }
            return;
        }
        if (item == "ITEM_BADGE_3KAI_ITEM") {
            if (unit->m_Badge3kaiItem != 0) {
                unit->m_Badge3kaiItem--;
            }
            return;
        }
        if (item == "ITEM_BADGE_JUMP_ONLY") {
            if (unit->m_BadgeJumpOnly != 0) {
                unit->m_BadgeJumpOnly--;
            }
            return;
        }
        if (item == "ITEM_BADGE_HAMMER_ONLY") {
            if (unit->m_BadgeHammerOnly != 0) {
                unit->m_BadgeHammerOnly--;
            }
            return;
        }
    }
    if (flags & EQUIP_PARTY) {
        if (item == "ITEM_BADGE_2KAI_ITEM_P") {
            if (unit->m_Badge2kaiItem == 0 || --unit->m_Badge2kaiItem < 2) {
                if (unit->m_Badge3kaiItem != 0) {
                    unit->m_Badge3kaiItem--;
                }
            }
        }
    }
}

void BTLUNIT::unequipItem(u32 flags, const char* item) {
    if (m_Kind == "UNITKIND_NPC_SYSTEM") {
        return;
    }
    UnequipItem(this, flags, item);
    g_BattleWork->m_BadgeEquippedFlags = 0;
    {
        std::string id;
        pouch::PouchData* pouch = pouch::g_PouchData;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            id = pouch->equipBadges[i];
            if (id == "ITEM_BADGE_QUICK_CHANGE") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_QUICK_CHANGE;
            } else if (id == "ITEM_BADGE_HP_MIERU") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_HP_MIERU;
            } else if (id == "ITEM_BADGE_TIMING_OSHIEERU") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_TIMING_OSHIEERU;
            } else if (id == "ITEM_BADGE_HEART_DERU") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_HEART_DERU;
            } else if (id == "ITEM_BADGE_FLOWER_DERU") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_FLOWER_DERU;
            } else if (id == "ITEM_BADGE_COIN_COIN") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_COIN_COIN;
            } else if (id == "ITEM_BADGE_PIKKYORO_R") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_R;
            } else if (id == "ITEM_BADGE_PIKKYORO_B") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_B;
            } else if (id == "ITEM_BADGE_PIKKYORO_G") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_G;
            } else if (id == "ITEM_BADGE_PIKKYORO_Y") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_Y;
            } else if (id == "ITEM_BADGE_PIKKYORO_P") {
                g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_P;
            }
        }
    }
    reviseHpFp(false);
}

/** The HP each HP Plus badge (ITEM_BADGE_HEART_FUERU) adds. */
static inline s32 GetHeartFueruValue() {
    return static_cast<s32>(data::GetParamData("HEART_FUERU_VALUE", 0)->m_Value);
}
/** The FP each FP Plus badge (ITEM_BADGE_FLOWER_FUERU) adds. */
static inline s32 GetFlowerFueruValue() {
    return static_cast<s32>(data::GetParamData("FLOWER_FUERU_VALUE", 0)->m_Value);
}

void BTLUNIT::reviseHpFp(bool fromPouch) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (m_KindId != UNITKIND_PARTY) {
        if (m_KindId == UNITKIND_MARIO) {
            m_BaseMaxHp = pouch->maxHpBase;
            s32 heart = GetHeartFueruValue();
            m_MaxHp = static_cast<s16>(pouch->maxHpBase + m_BadgeHeartFueru * heart);
            m_BaseMaxFp = pouch->maxFpBase;
            s32 flower = GetFlowerFueruValue();
            m_MaxFp = static_cast<s16>(pouch->maxFpBase + m_BadgeFlowerFueru * flower);
            if (m_Hp > m_MaxHp) {
                m_Hp = m_MaxHp;
            }
        } else {
            s32 heart = GetHeartFueruValue();
            m_MaxHp = static_cast<s16>(m_BaseMaxHp + m_BadgeHeartFueru * heart);
            if (m_Hp > m_MaxHp) {
                m_Hp = m_MaxHp;
            }
            s32 flower = GetFlowerFueruValue();
            m_MaxFp = static_cast<s16>(m_BaseMaxFp + m_BadgeFlowerFueru * flower);
        }
        if (m_Fp > m_MaxFp) {
            m_Fp = m_MaxFp;
        }
    } else {
        s32 id = g_BattleWork->getPartyId(m_Kind);
        pouch::PouchParty& party = pouch::g_PouchData->party[id];
        m_BaseMaxHp = party.maxHpBase;
        s32 heart = GetHeartFueruValue();
        m_MaxHp = static_cast<s16>(party.maxHpBase + m_BadgeHeartFueru * heart);
        if (fromPouch) {
            m_Hp = party.hp;
        }
        if (m_Hp > m_MaxHp) {
            m_Hp = m_MaxHp;
        }
    }
}

const char* BTLUNIT::getTalkSound() const {
    return m_TalkSound[0] != '\0' ? m_TalkSound : "";
}

/** The sound of the unit's defeat, "" if it has none. */
const char* BTLUNIT::getDeadSound() const {
    return m_UnitData->m_DeadSound != nullptr ? m_UnitData->m_DeadSound : "";
}

// The run controls and flags every unit event starts with.
static const s32 EVENT_RUN_CTRL = 0x80;  // as::AS_RUNCTRL_BATTLE
static const u32 EVENT_CREATE_FLAGS = as::CONTEXT_MAIN_THREAD;

/** The script module of `handle` as a script handle, empty when it names none. */
static inline as::ScriptHandle GetScriptOf(const res::ResHandle& handle) {
    if (handle.get() == nullptr) {
        return as::ScriptHandle();
    }
    return handle.getAs<res::ResScript>()->getScript();
}

// Below this height a unit stands among the audience, in front of the stage.
static const f32 AUDIENCE_GROUND_Y = -25.0f;

/**
 * The endings of a unit's landing sounds by the stage's size (PouchData::batStageSet): in front of the stage, among the
 * audience.
 */
static const char* const s_UnitLandSuffixLow[] = {
    "_AudienceGymnasium",
    "_AudienceSmallTheater",
    "_AudienceLargeTheater",
    "_AudienceOperaHouse",
};
/** The endings of a unit's landing sounds by the stage's size, on the stage. */
static const char* const s_UnitLandSuffixHigh[] = {
    "_Gymnasium",
    "_SmallTheater",
    "_LargeTheater",
    "_OperaHouse",
};
/** The endings of a part's landing sounds. */
static const char* const s_PartsLandSuffix[] = {
    "_Gymnasium",
    "_SmallTheater",
    "_LargeTheater",
    "_OperaHouse",
};

/**
 * "<sound><suffix>" in `buffer`, or "<sound>_Plain" when the sound data has no such sound; ""
 * for no sound.
 */
static inline const char* MakeLandSound(char* buffer, const char* sound, const char* const* suffixes) {
    if (sound == nullptr || sound[0] == '\0') {
        return "";
    }
    const char* suffix = suffixes[pouch::g_PouchData->batStageSet];
    strcat(strcpy(buffer, sound), suffix);
    if (snd::g_Manager->FindData(buffer) == -1) {
        strcat(strcpy(buffer, sound), "_Plain");
    }
    return buffer;
}

const char* BTLUNIT::getLandSound() {
    static char s_Name[0x100];
    const char* const* suffixes = m_Position.get_y() < AUDIENCE_GROUND_Y ? s_UnitLandSuffixLow : s_UnitLandSuffixHigh;
    return MakeLandSound(s_Name, m_LandSound, suffixes);
}

const char* UNITPARTS::getLandSound() {
    static char s_Name[0x100];
    return MakeLandSound(s_Name, m_LandSound, s_PartsLandSuffix);
}

void UNITPARTS::stopSoundSignal(f32 fade) {
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base->m_SoundSignal.isValid()) {
        snd::SoundSignal::Stop(base->m_SoundSignal.Get<snd::SoundSignal>(), fade);
    }
}

/** Sets the ending added to the names of the sounds in the part's animations. */
void UNITPARTS::setSoundSignalAddName(const char* name) {
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base->m_SoundSignal.isValid()) {
        snd::SoundSignal::SetAddName(base->m_SoundSignal.Get<snd::SoundSignal>(), name);
    }
}

/** Plays the sounds in the part's animations under their plain names again. */
void UNITPARTS::clearSoundSignalAddName() {
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base->m_SoundSignal.isValid()) {
        snd::SoundSignal::SetAddName(base->m_SoundSignal.Get<snd::SoundSignal>(), nullptr);
    }
}

UNITPARTS::~UNITPARTS() {}

void UNITPARTS::setBakeFade(const char* name, f32 fade) {
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj();
    if (obj != nullptr) {
        obj->setBakeFade(name, fade);
    }
}

void UNITPARTS::setPoseSpeedRate(f32 rate) {
    m_PoseSpeedRate = rate;
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base == nullptr) {
        return;
    }
    gfx::ModelAnim* anim = base->getCurrentObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr) {
        f32 speed = m_PoseFrameRate * rate * m_MotionSpeed;
        anim->m_Speed = speed;
    }
}

snd::VoiceHandle UNITPARTS::playSe(const char* name, f32 delay, f32 volume, f32 pitch) {
    snd::VoiceHandle voice;
    Model* model = m_Model.get();
    if (model == nullptr) {
        return voice;
    }
    voice = snd::se::Play(name, GetSoundSignalName(m_Unit, name).c_str(), snd::Handle(model->m_SoundActor),
                          snd::Fade(0.0f), delay, volume);
    if (voice.isValid() && pitch != 0.0f) {
        voice.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
    }
    return voice;
}

snd::VoiceHandle UNITPARTS::playSePos(const char* name, f32 delay, f32 volume, f32 pitch) {
    snd::VoiceHandle voice;
    BTLUNIT* unit = m_Unit;
    f32 x, y, z;
    getPosition(&x, &y, &z);
    math::Vec3 pos = math::Vec3(x, y, z) * ui::g_DispScale;
    voice = snd::se::PlayPos(name, GetSoundSignalName(unit, name).c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                             snd::Fade(0.0f), delay, volume);
    if (voice.isValid() && pitch != 0.0f) {
        voice.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
    }
    return voice;
}

/** Plays sound `name` at the part, never far from the middle of the stage. `delay` waits before it starts. */
snd::VoiceHandle UNITPARTS::playSeVecPos(const char* name, f32 delay, f32 volume, f32 pitch) {
    snd::VoiceHandle voice;
    Model* model = m_Model.get();
    if (model == nullptr) {
        return voice;
    }
    // The model's sound position, kept within 20 of the stage's middle to the left and right.
    snd::fnd::Vec3 pos = snd::Handle(model->m_SoundActor).Get<snd::Actor>()->GetSurroundPos();
    if (pos.x < -20.0f) {
        pos.x = -20.0f;
    } else if (pos.x > 20.0f) {
        pos.x = 20.0f;
    }
    voice = snd::se::PlayPos(name, GetSoundSignalName(m_Unit, name).c_str(), pos, snd::Fade(0.0f), delay, volume);
    if (voice.isValid() && pitch != 0.0f) {
        voice.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
    }
    return voice;
}

snd::VoiceHandle BTLUNIT::playSe(const char* name, f32 delay, f32 volume, f32 pitch) {
    return getBodyParts()->playSe(name, delay, volume, pitch);
}

snd::VoiceHandle BTLUNIT::playSePos(const char* name, f32 delay, f32 volume, f32 pitch) {
    UNITPARTS* body = findBodyParts();
    if (body->m_Model.get() == nullptr) {
        // The first part with the sound attribute, or the first part.
        s32 id = -1;
        for (UNITPARTS* parts = m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & PARTSATTR_SOUND_SOURCE) {
                id = parts->getId();
                break;
            }
        }
        body = getParts(id);
    }
    return body->playSeVecPos(name, delay, volume, pitch);
}

math::Vec3 BTLUNIT::getHitPos(UNITPARTS* parts) {
    s32 dir = g_BattleWork->m_Alliances[m_Belong].m_FaceDirection;
    f32 x, y, z;
    parts->getPosition(&x, &y, &z);
    math::Vec3 pos;
    pos.set_x(x + parts->m_HitBaseOffset.get_x() * m_StatusMg * dir);
    pos.set_y(y + parts->m_HitBaseOffset.get_y() * m_StatusMg);
    pos.set_z(z + parts->m_HitBaseOffset.get_z() * m_StatusMg);
    pos.set_x(pos.get_x() + m_StatusMg * parts->m_HitOffset.get_x() * dir);
    pos.set_y(pos.get_y() + m_StatusMg * parts->m_HitOffset.get_y());
    pos.set_z(pos.get_z() + m_StatusMg * parts->m_HitOffset.get_z());
    return pos;
}

// FAKE: noinline: the original has it as a function of its own, called by BattleSetStatusDamage.
__attribute__((noinline)) void BTLUNIT::getHitPos(UNITPARTS* parts, math::Vec3* out) {
    *out = getHitPos(parts);
}

/** Whether `script` has the function `func`. The script's resource is not checked. */
bool HasEventFunction(res::ResHandle& script, const char* func) {
    as::Manager* manager = as::g_Manager;
    as::ScriptHandle module = script.getAs<res::ResScript>()->getScript();
    char buf[0x100];
    sprintf(buf, "void %s(void)", func);
    std::string decl(buf);
    return manager->findFunction(module, decl.c_str()) != nullptr;
}

static inline std::string FormatEventName(const char* kind, u32 id, const char* event);
static inline std::string FormatEventDecl(const char* func);

as::ContextHandle RunEvent(res::ResScript* script, const char* name, u32 id, const char* func, s32 arg) {
    as::ContextHandle context;
    as::Manager* manager = as::g_Manager;
    as::ScriptHandle module = script->getScript();
    if (manager->findFunction(module, FormatEventDecl(func).c_str()) == nullptr) {
        return context;
    }
    context = as::g_Manager->createNamedContext(FormatEventName(name, id, "none").c_str(), script->getScript(),
                                                FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                EVENT_CREATE_FLAGS);
    return context;
}

/** Takes every status off the unit, with the glow of a charge on its models. */
// FAKE: noinline: keeps it a function of its own, as in the original.
__attribute__((noinline)) void BTLUNIT::clearAllStatus() {
    memset(&m_Status, 0, sizeof(m_Status));
    for (s32 i = 0; i < UNIT_PARTS_MAX; i++) {
        UNITPARTS* parts = m_PartsTable[i];
        if (parts == nullptr || parts->m_Model.get() == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = parts->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj();
        if (obj != nullptr) {
            std::map<u16, gfx::ModelComponent*>::iterator it = obj->m_Components.find(gfx::ChargeComponent::KIND);
            if (it != obj->m_Components.end()) {
                gfx::ChargeComponent* charge = static_cast<gfx::ChargeComponent*>(it->second);
                if (charge != nullptr && charge->m_Enable) {
                    charge->m_Enable = false;
                    if (charge->m_Model != nullptr) {
                        charge->m_Model->m_DefaultShaderType = gfx::MODEL_SHADER_BASE;
                    }
                }
            }
        }
    }
    for (s32 i = 0; i < STATUS_CHANGE_INFO_MAX; i++) {
        StatusChangeInfo& info = m_StatusChangeInfo[i];
        info.m_Status = -1;
        info.m_Strength = 0;
        info.m_Stagger = 0;
        info.m_StackOffset = 0;
        info.reserved_10[0] = 0;
        info.reserved_10[1] = 0;
    }
    m_StatusChangeSerial = 0;
    g_BattleWork->m_UIManager->getUI<ui::UIStatusIcon>()->resetIcons(this);
}

void BTLUNIT::setParamFromPouch() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (m_KindId == UNITKIND_MARIO) {
        m_Hp = pouch->hp;
        // Which way Mario faces in the field, for a game over in the battle.
        if (!pouch->inBattle) {
            if (fld::player::g_Manager != nullptr && fld::player::g_Manager->find("mario") != nullptr) {
                pouch->gameoverIsLeft = fld::player::g_Manager->find("mario")->m_Direction.isLeft();
            } else {
                pouch->gameoverIsLeft = false;
            }
        } else {
            pouch->gameoverIsLeft = false;
        }
        m_Fp = pouch->fp;
        reviseHpFp(false);
    } else if (m_KindId == UNITKIND_PARTY) {
        s32 id = g_BattleWork->getPartyId(m_Kind);
        m_Hp = pouch::g_PouchData->party[id].hp;
        reviseHpFp(false);
        const BattlePartyKeep& keep = g_BattleWork->m_PartyKeep[TransPartyId(m_Kind)];
        f32 mg = keep.m_StatusMg;
        m_BaseStatusMg = mg;
        m_StatusMg = mg;
        m_StatusFlags = keep.m_StatusFlags;
        m_Status = keep.m_Status;
        m_SkillDisableTurn = keep.m_SkillDisableTurn;
        m_ItemDisableTurn = keep.m_ItemDisableTurn;
        if (m_Hp < 1) {
            m_Status.m_KoTurn = 1;
        }
    }
}

/**
 * Writes Mario's HP and FP, or the partner's HP, back to the pouch. A partner's statuses are kept too, for
 * when it comes back into the battle.
 */
void BTLUNIT::setParamToPouch() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (m_KindId != UNITKIND_PARTY) {
        if (m_KindId == UNITKIND_MARIO) {
            pouch->hp = m_Hp;
            pouch->fp = m_Fp;
        }
    } else {
        s32 id = g_BattleWork->getPartyId(m_Kind);
        pouch::PouchData* data = pouch::g_PouchData;
        data->party[id].hp = m_Hp;
        BattlePartyKeep& keep = g_BattleWork->m_PartyKeep[TransPartyId(m_Kind)];
        keep.m_StatusMg = m_StatusMg;
        keep.m_StatusFlags = m_StatusFlags;
        keep.m_Status = m_Status;
        keep.m_SkillDisableTurn = m_SkillDisableTurn;
        keep.m_ItemDisableTurn = m_ItemDisableTurn;
    }
}

bool BattleUnitDelete(BTLUNIT* unit, bool stopScript) {
    s32 slot = 0;
    for (; slot < UNIT_MAX; slot++) {
        if (BattleGetUnitPtr(g_BattleWork, slot) == unit) {
            break;
        }
    }
    if (slot >= UNIT_MAX) {
        return false;
    }
    unit->stopAllEvents();
    if (stopScript) {
        res::ResHandle& script = unit->m_ScriptRes;
        as::g_Manager->stopScript(script.getAs<res::ResScript>()->getScript(), true);
    }
    s32 id = unit->m_Id;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        if (g_BattleWork->m_UnitOrder[i] == id) {
            g_BattleWork->m_UnitOrder[i] = -1;
        }
    }
    // A party member that had its item stolen keeps it lost in the battle setup.
    if ((unit->m_UnitFlags & UNITFLAG_ItemStolen) && unit->m_PartyNumber >= 0) {
        BattleSetData* set = g_BattleWork->m_FieldBattleInfo->m_SetData;
        set->m_StolenItem[unit->m_PartyNumber] = unit->m_StolenItem;
        set->m_StolenWork[unit->m_PartyNumber] = unit->m_StolenCoin;
    }
    BattleStatusEffectDelete(unit);
    g_BattleWork->m_UIManager->getUI<ui::UIStatusIcon>();
    g_BattleAllocator.Free(unit->m_StatusIconWork);
    unit->m_StatusIconWork = nullptr;
    if (unit->m_KindWork != nullptr) {
        if (unit->m_KindWorkFree != nullptr) {
            unit->m_KindWorkFree(unit);
        } else {
            g_BattleAllocator.Free(unit->m_KindWork);
        }
    }
    for (UNITPARTS* parts = unit->m_Parts; parts != nullptr;) {
        UNITPARTS* next = parts->m_Next;
        if (parts->m_EntryIndex != -1) {
            parts->m_EntryIndex = -1;
        }
        // The models go back to the model manager.
        if (Model* model = parts->m_Model.get()) {
            model->remove();
        }
        for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
            if (Model* model = parts->m_BlurModels[i].get()) {
                model->remove();
            }
        }
        parts->~UNITPARTS();
        g_PartsPool.Free(parts);
        parts = next;
    }
    BattleSetUnitPtr(g_BattleWork, slot, nullptr);
    unit->~BTLUNIT();
    g_UnitPool.Free(unit);
    return true;
}

/** Moves the audience count by `rate` of its base count, the cheer of a unit falling into danger. */
static inline void CheerPinch(f32 rate) {
    // AudienceWork::addTargetNum(m_BaseNum * rate, 0.0f).
    AudienceWork* audience = g_BattleWork->m_Audience;
    f32 num = audience->m_BaseNum * rate;
    f32 extra = audience->m_TargetExtraNum + 0.0f;
    audience->m_TargetExtraNum = extra;
    f32 step = num;
    if (extra > 0.0f && num < 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra < 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    } else if (extra < 0.0f && num > 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra > 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    }
    audience->stepTargetNum(step);
    if (audience->m_TargetNum < 0.0f) {
        audience->m_TargetNum = 0.0f;
    }
    if (audience->m_TargetNum > static_cast<f32>(audience->m_Max)) {
        audience->m_TargetNum = static_cast<f32>(audience->m_Max);
    }
    if (audience->m_TargetExtraNum < -1000.0f) {
        audience->m_TargetExtraNum = -1000.0f;
    } else if (audience->m_TargetExtraNum > 1000.0f) {
        audience->m_TargetExtraNum = 1000.0f;
    }
}

void BTLUNIT::checkPinchStatus(bool first) {
    if (m_Hp > m_UnitData->m_PinchHp || m_Hp >= m_MaxHp) {
        if (m_StatusFlags & STATUSFLAG_DANGER) {
            m_StatusFlags &= ~STATUSFLAG_DANGER;
        }
    } else if (!(m_StatusFlags & STATUSFLAG_DANGER)) {
        m_StatusFlags |= STATUSFLAG_DANGER;
        if (!first && m_KindId == UNITKIND_MARIO) {
            CheerPinch(15.0f * 0.01f);
            // FAKE: an empty barrier, so that the compiler does not merge this call with the one below.
            FAKE_BARRIER();
        }
    }
    if (m_Hp > m_UnitData->m_DangerHp || m_Hp >= m_MaxHp) {
        if (m_StatusFlags & STATUSFLAG_PINCH) {
            m_StatusFlags &= ~STATUSFLAG_PINCH;
        }
        return;
    }
    if (m_StatusFlags & STATUSFLAG_PINCH) {
        return;
    }
    m_StatusFlags |= STATUSFLAG_PINCH;
    if (!(m_StatusFlags & STATUSFLAG_DANGER) && !first && m_KindId == UNITKIND_MARIO) {
        CheerPinch(5.0f * 0.01f);
    }
}

s32 BTLUNIT::getWeaponCost(data::WEAPON* weapon) {
    s32 cost = weapon->m_ItemValue;
    const char* id = weapon->m_ItemId;
    if (id != nullptr && strcmp(id, "ITEM_NULL") != 0) {
        // How many of the weapon's badge Mario wears (one while the badges are switched).
        s32 count = 0;
        std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == id) {
                count++;
            }
        }
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
            count = 1;
        }
        // The attack badges double their cost with each copy, the status ones add theirs.
        if (strcmp(weapon->m_ItemId, "ITEM_BADGE_GATSUN_JUMP") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_DOKAN_JUMP") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_TUGITUGI_JUMP") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_RENZOKU_JUMP") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_TATSUMAKI_JUMP") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_GATSUN_NAGURI") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_DOKAN_NAGURI") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_JISHIN_HAMMER") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_ULTRA_JISHIN_HAMMER") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_HAMMER_NAGERU") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_FIRE_NAGURI") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_CHARGE") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_CHARGE_P") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_SUPER_CHARGE") == 0 ||
            strcmp(weapon->m_ItemId, "ITEM_BADGE_SUPER_CHARGE_P") == 0) {
            cost = static_cast<s32>(cost * ldexp(1.0, count - 1));
        } else if (strcmp(weapon->m_ItemId, "ITEM_BADGE_MINIMINI_FUMI") == 0 ||
                   strcmp(weapon->m_ItemId, "ITEM_BADGE_NEMURASE_FUMI") == 0 ||
                   strcmp(weapon->m_ItemId, "ITEM_BADGE_FUNYAFUNYA_JUMP") == 0 ||
                   strcmp(weapon->m_ItemId, "ITEM_BADGE_CONFUSE_HAMMER") == 0 ||
                   strcmp(weapon->m_ItemId, "ITEM_BADGE_ICE_NAGURI") == 0) {
            cost = count * cost;
        }
    }
    // Flower Savers take one each, down to 1; a free weapon stays free.
    s32 saved = cost - m_BadgeFlowerSetuyaku;
    if (saved < 2) {
        saved = 1;
    }
    u32 result = cost != 0 ? saved : 0;
    if (result > 998) {
        result = 999;
    }
    return result;
}

/** Sets the FP of the unit that pays FP for `unit` (Mario for a partner), as a 16-bit value. */
static inline void SetFpPayerFp(BTLUNIT* unit, s16 fp) {
    GetFpPayer(unit)->m_Fp = fp;
}

/** Adds `add` to the pouch's star power (in hundredths), kept between 0 and the maximum. */
static inline void AddPouchAp(s32 add) {
    s16 ap = pouch::g_PouchData->ap + add;
    if (ap < 0) {
        ap = 0;
    }
    pouch::g_PouchData->ap = std::min(ap, pouch::g_PouchData->maxAp);
}

/** Pays the FP of `weapon` and counts it in the action record. */
void BTLUNIT::payWeaponCost(data::WEAPON* weapon) {
    s32 fp = GetFpPayer(this)->m_Fp;
    s32 cost = getWeaponCost(weapon);
    BattleWork* battle = g_BattleWork;
    if (!(battle->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
        SetFpPayerFp(this, fp - cost);
    }
    // The action record: FP spent and moves that cost FP, each up to 100.
    u32* moves = nullptr;
    if (m_KindId == UNITKIND_MARIO) {
        u32 total = battle->m_MarioFpSpent + static_cast<u8>(cost);
        battle->m_MarioFpSpent = total > 99 ? 100 : total;
        moves = &battle->m_MarioFpMoves;
    } else if (m_KindId == UNITKIND_PARTY) {
        u32 total = battle->m_PartyFpSpent + static_cast<u8>(cost);
        battle->m_PartyFpSpent = total > 99 ? 100 : total;
        moves = &battle->m_PartyFpMoves;
    }
    if (moves != nullptr && *moves < 100) {
        (*moves)++;
    }
    if (!(battle->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
        // The star power cost, in hundredths in the pouch.
        AddPouchAp(-weapon->m_SpCost * 100);
    }
}

/** The shell that guards unit `id`, or null, and its index in `outIndex`. With `isNone`, `id` is `Same` (no value). */
static inline BTLUNIT* getGuardKouraImpl(s32 id, bool isNone, s32* outIndex) {
    BTLUNIT* koura;
    s32 i;
    for (i = 0; i < UNIT_MAX; i++) {
        koura = g_BattleWork->m_Units[i];
        FAKE_CLOBBER();
        if (koura != nullptr && koura->m_Kind == "UNITKIND_MARIO_KOURA") {
            // The shell's unit work 0 names the unit it guards: a value of any type, or `Same` for none.
            const UnitWork& work = koura->m_UnitWork[0];
            bool same;
            switch (work.m_Type) {
            case UNITWORK_INT:
                same = (isNone ? Same : id) == static_cast<s32>(work.m_Value.i);
                break;
            case UNITWORK_FLOAT:
                same = (isNone ? Same : id) == static_cast<s32>(work.m_Value.f);
                break;
            case UNITWORK_STRING:
                same = work.m_Value.i == id;
                break;
            case UNITWORK_POINTER:
                // FAKE: the annotation hides the value, so that the compiler keeps this case apart from the one above.
                same = __builtin_annotation(work.m_Value.i, "fake") == id;
                break;
            case Same:
                same = isNone;
                break;
            default:
                same = !isNone;
                break;
            }
            if (!same) {
                continue;
            }
            break;
        }
    }
    *outIndex = i;
    return koura;
}

// FAKE: noinline: keeps it a function of its own, as in the original.
__attribute__((noinline)) BTLUNIT* BTLUNIT::getGuardKoura() {
    s32 id = m_Id;
    // FAKE: the annotation hides the value, so that the test of `id` does not change the search.
    s32 id2 = __builtin_annotation(id, "fake");
    s32 i;
    BTLUNIT* koura;
    if (id == Same) {
        koura = getGuardKouraImpl(id2, true, &i);
    } else {
        koura = getGuardKouraImpl(id2, false, &i);
    }
    if (static_cast<u32>(i) >= UNIT_MAX) {
        return nullptr;
    }
    return koura;
}

void BTLUNIT::hpGaugeMain() {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (m_HpGaugeTimer > 0.0f) {
        f32 timer = m_HpGaugeTimer - step;
        m_HpGaugeTimer = timer;
        if (timer <= 0.0f) {
            m_HpGaugeFrom = m_HpGaugeTo;
            f32 rate = static_cast<f32>(m_Hp) / m_MaxHp;
            m_HpGaugeRateFrom = rate;
            m_HpGaugeRateTo = rate;
        } else if (m_HpGaugeMode == HPGAUGE_MODE_FROM) {
            f32 rate = static_cast<f32>(m_Hp) / m_MaxHp;
            m_HpGaugeRateTo = rate;
            f32 t = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_DOUBLE_ACCEL, static_cast<s32>(timer), m_HpGaugeTime,
                               false);
            m_HpGaugeRateFrom = rate + t * (m_HpGaugeFrom - m_HpGaugeTo) / m_MaxHp;
        } else {
            m_HpGaugeRateFrom = 0.0f;
            f32 rate = static_cast<f32>(m_Hp) / m_MaxHp;
            f32 t = IntplValue(0.0f, 1.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(timer), m_HpGaugeTime, false);
            m_HpGaugeRateTo = rate + t * (m_HpGaugeFrom - m_HpGaugeTo) / m_MaxHp;
        }
    }
    f32 delay = m_HpGaugeDelayTimer;
    if (delay > 0.0f) {
        delay -= pouch::g_PouchData->fieldTimeStep;
        m_HpGaugeDelayTimer = delay;
    }
    if ((m_UnitFlags & UNITFLAG_HPDamageGaugeDisp) && delay <= 0.0f && (m_HpGaugeFlags & HPGAUGEFLAG_LAST_ATTACK)) {
        m_UnitFlags &= ~UNITFLAG_HPDamageGaugeDisp;
        m_HpGaugeFlags &= ~HPGAUGEFLAG_LAST_ATTACK;
    }
}

/** The items an enemy can use from its hold (GetUsableItem). */
static const char* const s_EnemyUsableItems[] = {
    "ITEM_USE_KAMINARI_GOROGORO",
    "ITEM_USE_FIRE_FLOWER",
    "ITEM_USE_POW_BLOCK",
    "ITEM_USE_KAMINARI_DOKKAN",
    "ITEM_USE_KIRAKIRA_OTOSHI",
    "ITEM_USE_KOORINO_IBUKI",
    "ITEM_USE_YURAYURA_JISHIN",
    "ITEM_USE_SUITOORU",
    "ITEM_USE_NEMURE_YOIKOYO",
    "ITEM_USE_STOP_WATCH",
    "ITEM_USE_GURUGURU_MEMAWASHI",
    "ITEM_USE_MINIMINI_KUN",
    "ITEM_USE_FUNYAFUNYA_KUN",
    "ITEM_USE_MADOWASENO_KONA",
    "ITEM_USE_DEKADEKA_DRINK",
    "ITEM_USE_KATIKATI_KOURA",
    "ITEM_USE_TERESANO_FUKU",
    "ITEM_USE_BIRIBIRI_KINOKO",
    "ITEM_USE_TEKI_YOKEERU",
    "ITEM_USE_KINOKO",
    "ITEM_USE_SUPER_KINOKO",
    "ITEM_USE_ULTRA_KINOKO",
    "ITEM_USE_KINKYUU_KINOKO",
    "ITEM_USE_SINABITA_KINOKO",
    "ITEM_USE_JIWAJIWA_KINOKO",
    "ITEM_USE_HOTDOG",
    "ITEM_USE_CAKE",
    "ITEM_USE_NANIGA_OKORUKANA",
    "ITEM_USE_SHIKAESHINO_KONA",
};

const char* GetUsableItem(const char* item) {
    const fld::item::ItemData* data = fld::data::GetItemData(item);
    if (data->kind >= fld::item::ITEM_KIND_BADGE_JUMP && data->kind <= fld::item::ITEM_KIND_BADGE_OTHER) {
        return item;
    }
    for (const char* usable : s_EnemyUsableItems) {
        if (data == fld::data::GetItemData(usable)) {
            return item;
        }
    }
    return "ITEM_NULL";
}

as::ContextHandle BTLUNIT::runDamageEvent(s32 code, const UnitWork& func) {
    StopEvent(m_DamageEventContext);
    StopEvent(m_WaitEventContext);
    StopEvent(m_PhaseEventContext);
    StopEvent(m_AttackEventContext);
    as::ContextHandle handle = RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "damage",
                                            func.getEventFuncName(), 0);
    handle->m_BattleUnitId = m_Id;
    m_DamageEventContext = handle;
    m_DamageCode = code;
    as::ContextHandle result;
    result = handle;
    return result;
}

as::ContextHandle BTLUNIT::startDamageEvent(s32 code) {
    as::ContextHandle handle;
    if (m_DamageEvent.m_Func.getInt() != 0) {
        handle = runDamageEvent(code, UnitWork(m_DamageEvent.m_Func));
    }
    as::ContextHandle result;
    result = handle;
    return result;
}

/** Runs the unit's event for the phase, or the one for an attack in unison. */
as::ContextHandle BTLUNIT::startPhaseEvent(bool unison) {
    // FAKE: the handles are built in place, without an empty handle first, and the last look-up is written out with a
    // branch hint: only so the two calls and the look-ups come out as in the original.
    union UninitHandle {
        as::ContextHandle h;
        UninitHandle() {}
        ~UninitHandle() {}
    };
    UninitHandle out;
    if (unison) {
        UninitHandle u;
        new (&u.h) as::ContextHandle(RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "phase",
                                                  m_UnisonPhaseEvent.m_Func.getEventFuncName(), 0));
        u.h->m_BattleUnitId = m_Id;
        // FAKE: nomerge keeps this call apart from its twin.
        [[clang::nomerge]] m_PhaseEventContext.as::Handle<as::Context>::operator=(u.h);
        new (&out.h) as::ContextHandle(u.h);
    } else {
        UninitHandle u;
        new (&u.h) as::ContextHandle(RunUnitEvent(m_ScriptRes, m_UnitData->m_ScriptName, m_Id, "phase",
                                                  m_PhaseEvent.m_Func.getEventFuncName(), 0));
        u.h->m_BattleUnitId = m_Id;
        // FAKE: nomerge keeps this call apart from its twin.
        [[clang::nomerge]] m_PhaseEventContext.as::Handle<as::Context>::operator=(u.h);
        new (&out.h) as::ContextHandle(u.h);
    }
    as::ContextHandle result;
    result.m_Serial = out.h.m_Serial;
    result.m_Index = out.h.m_Index;
    as::Context* ptr = nullptr;
    // Kept (possibly original): branch hint.
    if (__builtin_expect(result.m_Index != as::HandlePtr::INVALID_INDEX, 1)) {
        as::HandleEntry& entry = as::g_HandleTable[result.m_Index];
        if (entry.ptr != nullptr) {
            ptr = entry.serial == result.m_Serial ? static_cast<as::Context*>(entry.ptr) : nullptr;
        }
    }
    result.m_Ptr = ptr;
    return result;
}

/**
 * Turns on the locator `name` of the model's current render object, if its skeleton has the
 * bone, without hiding it by scale.
 */
static inline void EnableDecalLocator(Model* model, const char* name) {
    gfx::lct::Manager* locators = model->m_ModelLoads.m_Model.get()->getCurrentObj()->m_Locators;
    if (locators->findBoneIndex(name) < 0) {
        return;
    }
    gfx::lct::Locator* locator = model->m_ModelLoads.m_Model.get()->getCurrentObj()->m_Locators->find(name);
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsShownByScale = false;
}

bool UNITPARTS::isSetupReady() {
    if (m_SetupReady) {
        return true;
    }
    Model* model = m_Model.get();
    if (model != nullptr) {
        if (!model->m_StateReady) {
            return false;
        }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
            Model* blur = m_BlurModels[i].get();
            if (blur != nullptr && !blur->m_StateReady) {
                return false;
            }
        }
        // The blur copies show the decals of the model.
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
            if (Model* blur = m_BlurModels[i].get()) {
                EnableDecalLocator(blur, "Decal");
                EnableDecalLocator(blur, "Decal1");
            }
        }
    }
    m_SetupReady = true;
    return true;
}

void UNITPARTS::createLocator() {
    if (m_Model.get() == nullptr) {
        return;
    }
    gfx::models::DefaultObj* obj = m_Model->m_ModelLoads.m_Model.get()->getCurrentObj();
    m_Model->m_BoneNum = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton()->GetBoneCount();
    if (m_Model->m_BoneNum <= 0) {
        return;
    }
    // The bones' world positions are kept in a free block of the work block table, until the
    // battle ends.
    math::Vec3** positions = nullptr;
    u32 bytes = static_cast<u32>(m_Model->m_BoneNum) * 16;
    for (s32 i = 0; i < WORK_BLOCK_NUM; i++) {
        if (g_WorkBlocks[i].ptr == nullptr) {
            g_WorkBlocks[i].ptr = mem::g_Manager->Alloc(
                (bytes + 0x1f) & ~0x1fu, 0x20, 0);
            g_WorkBlocks[i].lifetime = WORK_BLOCK_BATTLE;
            positions = reinterpret_cast<math::Vec3**>(&g_WorkBlocks[i].ptr);
            break;
        }
    }
    m_Model->m_BoneWorldPos = positions;
    // A locator on each bone, its reference count raised when it is there already.
    for (s32 i = 0; i < m_Model->m_BoneNum; i++) {
        m_Model->m_ModelLoads.m_Model.get()->getCurrentObj()->m_Locators->add(i);
    }
}

/** The endings of a part's footsteps among the audience; on the stage they are those of s_PartsLandSuffix. */
static const char* const s_PartsFootstepSuffixLow[] = {
    "_AudienceGymnasium",
    "_AudienceSmallTheater",
    "_AudienceLargeTheater",
    "_AudienceOperaHouse",
};

void UNITPARTS::soundSignalMain() {
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base == nullptr) {
        return;
    }
    snd::SoundSignal* signal;
    {
        snd::Handle handle = base->m_SoundSignal;
        signal = handle.Get<snd::SoundSignal>();
    }
    if (signal == nullptr) {
        return;
    }
    // The unit's size and its own addition to the signal's sound names.
    std::string add = "";
    {
        s32 turn;
        s32 power;
        // FAKE: the annotations hide the two statuses, so that the compiler does not make versions of getStatus for
        // them.
        m_Unit->getStatus(__builtin_annotation(STATUS_BIG, "fake"), &turn, &power);
        if (turn != 0) {
            add.append("_Big");
        } else {
            // FAKE: hides the status, so that the compiler does not make a version of getStatus for it.
            m_Unit->getStatus(__builtin_annotation(STATUS_SMALL, "fake"), &turn, &power);
            if (turn != 0) {
                add.append("_Small");
            }
        }
    }
    if (m_Unit->m_SoundSignalAddName != "") {
        add.append(m_Unit->m_SoundSignalAddName);
    }
    snd::SoundSignal::SetAddName(signal, add.c_str());
    // A footstep the signal asked for: "<label><ground suffix>", else the signal's name, else
    // "<name>_Plain", from the body.
    if (signal->m_LastFrame == 1) {
        const char* suffix;
        if (m_Unit->m_Position.get_y() < AUDIENCE_GROUND_Y) {
            suffix = s_PartsFootstepSuffixLow[pouch::g_PouchData->batStageSet];
        } else {
            suffix = s_PartsLandSuffix[pouch::g_PouchData->batStageSet];
        }
        char name[0x100];
        strcpy(name, signal->m_LastLabel);
        strcat(name, suffix);
        if (snd::g_Manager->FindData(name) == -1) {
            strcpy(name, signal->m_LastName);
            if (snd::g_Manager->FindData(name) == -1) {
                strcpy(name, signal->m_LastName);
                strcat(name, "_Plain");
            }
        }
        m_Unit->getBodyParts()->playSe(name, 0.0f, 1.0f, 0.0f);
        signal->m_LastFrame = 0;
        signal->m_LastLabel[0] = '\0';
        signal->m_LastName[0] = '\0';
    }
}

/** The name a unit's event runs under: kind, unit number and event. */
static inline std::string FormatEventName(const char* kind, u32 id, const char* event) {
    char buf[0x100];
    sprintf(buf, "%s_%d_%s", kind, id, event);
    return std::string(buf);
}

/** How function `func` is written when it is looked up in a script. */
static inline std::string FormatEventDecl(const char* func) {
    char buf[0x100];
    sprintf(buf, "void %s(void)", func);
    return std::string(buf);
}

/**
 * The event runs from the item script when it has the function, else from the sub script when that has it,
 * else from the unit's own script (or from no module when it has none).
 */
as::ContextHandle RunUnitEvent(res::ResHandle& script, const char* kind, u32 id, const char* event,
                               const char* func, s32 arg) {
    as::ContextHandle context;
    if (g_ItemScript.get() != nullptr &&
        as::g_Manager->findFunction(GetScriptOf(g_ItemScript), FormatEventDecl(func).c_str()) != nullptr) {
        context = as::g_Manager->createNamedContext(FormatEventName(kind, id, event).c_str(),
                                                    g_ItemScript.getAs<res::ResScript>()->getScript(),
                                                    FormatEventDecl(func).c_str(), arg,
                                                    EVENT_RUN_CTRL, EVENT_CREATE_FLAGS);
        return context;
    }
    if (g_SubScript.get() != nullptr &&
        as::g_Manager->findFunction(GetScriptOf(g_SubScript), FormatEventDecl(func).c_str()) != nullptr) {
        context = as::g_Manager->createNamedContext(FormatEventName(kind, id, event).c_str(),
                                                    g_SubScript.getAs<res::ResScript>()->getScript(),
                                                    FormatEventDecl(func).c_str(), arg,
                                                    EVENT_RUN_CTRL, EVENT_CREATE_FLAGS);
        return context;
    }
    if (script.get() != nullptr) {
        context = as::g_Manager->createNamedContext(FormatEventName(kind, id, event).c_str(),
                                                    script.getAs<res::ResScript>()->getScript(),
                                                    FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                    EVENT_CREATE_FLAGS);
    } else {
        context = as::g_Manager->createNamedContext(FormatEventName(kind, id, event).c_str(), as::ScriptHandle(),
                                                    FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                    EVENT_CREATE_FLAGS);
    }
    return context;
}

/** The name a unit's second event runs under: kind, unit number, second number and event. */
static inline std::string FormatSubEventName(const char* kind, u32 id, u32 sub, const char* event) {
    char buf[0x100];
    sprintf(buf, "%s_%d_%d_%s", kind, id, sub, event);
    return std::string(buf);
}

as::ContextHandle RunUnitEvent(res::ResHandle& script, const char* kind, u32 id, u32 sub,
                               const char* event, const char* func, s32 arg) {
    as::ContextHandle context;
    // A kind's event borrowed through the sub script runs from there when the function is in it.
    if (g_SubScript.get() != nullptr &&
        as::g_Manager->findFunction(GetScriptOf(g_SubScript), FormatEventDecl(func).c_str()) != nullptr) {
        context = as::g_Manager->createNamedContext(FormatSubEventName(kind, id, sub, event).c_str(),
                                                    g_SubScript.getAs<res::ResScript>()->getScript(),
                                                    FormatEventDecl(func).c_str(), arg,
                                                    EVENT_RUN_CTRL, EVENT_CREATE_FLAGS);
        return context;
    }
    if (script.get() != nullptr) {
        context = as::g_Manager->createNamedContext(FormatSubEventName(kind, id, sub, event).c_str(),
                                                    script.getAs<res::ResScript>()->getScript(),
                                                    FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                    EVENT_CREATE_FLAGS);
    } else {
        context = as::g_Manager->createNamedContext(FormatSubEventName(kind, id, sub, event).c_str(),
                                                    as::ScriptHandle(), FormatEventDecl(func).c_str(), arg,
                                                    EVENT_RUN_CTRL, EVENT_CREATE_FLAGS);
    }
    return context;
}

as::ContextHandle RunEvent(const char* name, const char* func, s32 arg) {
    as::ContextHandle context;
    context = as::g_Manager->createNamedContext(FormatEventName(name, 0, "none").c_str(), as::ScriptHandle(),
                                                FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                EVENT_CREATE_FLAGS);
    return context;
}

as::ContextHandle RunEvent(const char* name, u32 id, const char* func, s32 arg) {
    as::ContextHandle context;
    context = as::g_Manager->createNamedContext(FormatEventName(name, id, "none").c_str(), as::ScriptHandle(),
                                                FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                EVENT_CREATE_FLAGS);
    return context;
}

as::ContextHandle RunUnitEvent(const char* kind, u32 id, const char* event, const char* func, s32 arg) {
    as::ContextHandle context;
    context = as::g_Manager->createNamedContext(FormatEventName(kind, id, event).c_str(), as::ScriptHandle(),
                                                FormatEventDecl(func).c_str(), arg, EVENT_RUN_CTRL,
                                                EVENT_CREATE_FLAGS);
    return context;
}

/**
 * Starts the event `event` (function `func`) of `unit` from its own kind script and marks the context as the
 * unit's.
 */
// FAKE: not in the header, so that its callers inline it only when the program is linked.
void RunUnitOwnEvent(BTLUNIT* unit, const char* event, const char* func) {
    as::ContextHandle handle =
        RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    handle.get()->m_BattleUnitId = unit->m_Id;
}

void KillEvent(const as::ContextHandle& handle) {
    as::ContextHandle context(handle.get());
    as::g_Manager->stopContext(context, true);
}

/** Loads the kind script `dir`/`name` into `handle`, releasing what it held. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void LoadKindScript(res::ResHandle& handle, const char* dir, const char* name) {
    if (handle.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(handle.get()));
    }
    res::PushCategory(res::RES_CATEGORY_BATTLE);
    char path[0x100];
    sprintf(path, "contents:/script/wld/btl/unit/%s/%s.bin", dir, name);
    res::ResHandle loaded = res::g_ResManager->loadNow<res::ResScript>(path);
    res::g_ResManager->popCategory();
    handle = loaded;
}

void LoadSubScript(const char* dir, const char* name) {
    LoadKindScript(g_SubScript, dir, name);
}

/** Releases the script of the shared battle events. */
void ReleaseSubScript() {
    if (g_SubScript.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(g_SubScript.get()));
    }
}

/** Loads the item script `dir`/`name`, releasing the last one. */
void LoadItemScript(const char* dir, const char* name) {
    char path[0x100];
    if (g_ItemScript.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(g_ItemScript.get()));
    }
    res::PushCategory(res::RES_CATEGORY_BATTLE);
    sprintf(path, "contents:/script/wld/btl/unit/%s/%s.bin", dir, name);
    res::ResHandle loaded = res::g_ResManager->loadNow<res::ResScript>(path);
    res::g_ResManager->popCategory();
    g_ItemScript = loaded;
}

/** Stops every event of the shared battle script. */
void StopSubScript() {
    if (g_SubScript.get() != nullptr) {
        as::g_Manager->stopScript(GetScriptOf(g_SubScript), true);
    }
}

/** Stops every event of the item script. */
void StopItemScript() {
    if (g_ItemScript.get() != nullptr) {
        as::g_Manager->stopScript(GetScriptOf(g_ItemScript), true);
    }
}

/** btl::pm2's RunFuncInit: it checks the unit id and does nothing else in this build. */
static void RunFuncInit(s32 id, const as::string& func) {
    BattleTransID(as::Context::current(), id);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Pm2Namespace("btl::pm2");
static as::RegisterGlobalFunction s_RunFuncInit("btl::pm2", asFUNCTION(RunFuncInit),
                                                "void RunFuncInit(as_s32 id, const string& func)");

}  // namespace unit
}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

/** The guard windows of `unit`: Mario's, else the partner's. */
static inline ACGuardWindow* GetGuardWindow(ACWork* ac, unit::BTLUNIT* unit) {
    return unit->m_KindId == UNITKIND_MARIO ? reinterpret_cast<ACGuardWindow*>(&ac->m_MarioGuardTime)
                                            : reinterpret_cast<ACGuardWindow*>(&ac->m_PartyGuardTime);
}

void BattleAcHelpMain() {
    BattleWork* work;
    switch (g_ACHelpDisp.m_State) {
    case ACHELP_STATE_HIDDEN:
    case ACHELP_STATE_STOPPED: {
        // FAKE: hides the variable's address, so that each case reads g_BattleWork on its own.
        BattleWork** p = &g_BattleWork;
        FAKE_VALUE_VOLATILE(p);
        work = *p;
        goto close;
    }
    default:
        work = g_BattleWork;
        if (__builtin_expect(!(work->m_BattleFlags & BATTLEFLAG_FIRST_ATTACK), 1) && g_ACHelpDisp.m_Message != nullptr) {
            // FAKE: hides the value, so that the test is of one bit, as in the original.
            u32 open = g_ACHelpOpen;
            FAKE_VALUE(open);
            if (!(open & 1)) {
                g_ACHelpOpen = true;
                work->m_UIManager->getUI<ui::UIHelpAC>()->start();
            }
        } else {
        close:
            // FAKE: hides the value, so that it is compared with 1, as in the original.
            u32 open = g_ACHelpOpen;
            FAKE_VALUE(open);
            if (__builtin_expect(open == 1, 1)) {
                // The window stays a little before it closes.
                g_ACHelpOpen = false;
                ui::UIHelpAC* help = work->m_UIManager->getUI<ui::UIHelpAC>();
                help->m_Timer = 10.0f;
                help->m_State = ui::HELP_AC_STATE_TIMED;
            }
        }
        break;
    }
    if (g_ACHelpDisp.m_Speed > 0.0f) {
        g_ACHelpDisp.m_Speed -= pouch::g_PouchData->fieldTimeStep;
    } else if (g_ACHelpDisp.m_Closing != g_ACHelpDisp.m_ClosingApplied) {
        bool closing = g_ACHelpDisp.m_Closing;
        g_ACHelpDisp.m_ClosingApplied = closing;
        g_BattleWork->m_UIManager->getUI<ui::UIAudience>()->m_WindowVisible = closing;
        if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
            g_BattleWork->m_UIManager->getUI<ui::UIArena>()->m_Visible = g_ACHelpDisp.m_ClosingApplied;
        }
    }
}

/** Counts down `time` by this frame's step while it runs. */
static inline void StepGuardTime(f32& time) {
    if (time > 0.0f) {
        time -= pouch::g_PouchData->fieldTimeStep;
    }
}

namespace {

// The levels of the guard's difficulty: Simplifier badges take from the middle one, Unsimplifiers add to it.
const s32 AC_LEVEL_NUM = 7;
const s32 AC_LEVEL_NORMAL = 3;

/** Whether the event script behind `handle` runs, as IsRunningEvent tells. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsRunningEventInline(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           as::g_HandleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == as::Context::STATE_RUNNING;
}

/** Whether the script `context`, which still exists, runs. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsContextRunning(as::Context* context) {
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** A copy of `handle` with its pointer looked up again. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline as::ContextHandle CopyHandle(const as::ContextHandle& handle) {
    as::ContextHandle copy;
    copy.m_Serial = handle.m_Serial;
    copy.m_Index = handle.m_Index;
    copy.m_Ptr = handle.get();
    return copy;
}

// FAKE: the original's KillEvent and IsRunningEvent take the handle by value (the same code as a
// reference to it): each call has its own copy on the stack.
typedef void (*KillEventByValue)(as::ContextHandle);
typedef bool (*IsRunningEventByValue)(as::ContextHandle);
#define KILL_EVENT(handle) reinterpret_cast<KillEventByValue>(&unit::KillEvent)(CopyHandle(handle))
#define IS_RUNNING_EVENT(handle) reinterpret_cast<IsRunningEventByValue>(&unit::IsRunningEvent)(CopyHandle(handle))

/** Whether neither the time of a guard nor of a counter runs. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsWindowClosed(const f32& guard, const f32& counter) {
    return counter <= 0.0f && guard <= 0.0f;
}

/** Whether `key` was pressed this frame and may start its guard. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsGuardPress(bool enabled, u32 key) {
    return (g_BtlPads[0].m_Trigger[0] & key) && enabled;
}

/** Whether the event script behind `handle` still runs (IsContextRunning, for the test of the damage event). */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsEventActive(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
        as::g_HandleTable[context->m_HandleIndex].ptr == context) {
        if (context->m_State == as::Context::STATE_RUNNING) {
            return true;
        }
    }
    return false;
}

/** Whether a guard may start: neither the time of a guard nor of a counter runs (asked after the counter key's test). */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsWindowOpenable(const f32& guard, const f32& counter) {
    return !(counter > 0.0f) && guard <= 0.0f;
}

/** Whether one of the message window's explanations is open, as in UIMessage::isOpen. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsMessageOpenInline(const ui::UIMessage* message) {
    for (s32 i = 0; i < ui::MESSAGE_EXPLAIN_MAX; i++) {
        if (message->m_Explains[i].m_State != ui::UIMessage::EXPLAIN_STATE_CLOSED) {
            return true;
        }
    }
    return false;
}

/** Sets how fast the part's pose plays, on the part and on its model. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SetPoseSpeedRateInline(unit::UNITPARTS* parts, f32 rate) {
    parts->m_PoseSpeedRate = rate;
    unit::Model* model = parts->m_Model.get();
    if (model == nullptr) {
        return;
    }
    base::Model* base = model->m_ModelLoads.m_Model.get();
    if (base == nullptr) {
        return;
    }
    gfx::ModelAnim* anim = base->getCurrentObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr) {
        f32 speed = parts->m_PoseFrameRate * rate * parts->m_MotionSpeed;
        anim->m_Speed = speed;
    }
}

}  // namespace

void BattleActionCommandGuardMain(ACWork* ac) {
    data::WeaponAC* defence = data::g_WeaponACTable.Find("MARIO_WEAPON_DEFENCE");
    data::WeaponAC* counter = data::g_WeaponACTable.Find("MARIO_WEAPON_COUNTER");
    s32 guardFrames[AC_LEVEL_NUM];
    s32 counterFrames[AC_LEVEL_NUM];
    s32 guardMashFrames[AC_LEVEL_NUM];
    s32 counterMashFrames[AC_LEVEL_NUM];
    for (s32 i = 0; i < AC_LEVEL_NUM; i++) {
        guardFrames[i] = defence->m_Params[i][0];
        counterFrames[i] = counter->m_Params[i][0];
        // The guard has no value of its own here: both use the counter's.
        guardMashFrames[i] = counter->m_Params[i][1];
        counterMashFrames[i] = counter->m_Params[i][1];
    }
    s32 defenceMash = defence->m_Params[AC_LEVEL_NORMAL][0];

    unit::BTLUNIT* mario = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* u = g_BattleWork->m_Units[i];
        if (u != nullptr && u->m_KindId == UNITKIND_MARIO && u->m_Belong == unit::BTL_BELONG_PLAYER) {
            mario = u;
            break;
        }
    }
    if (mario == nullptr) {
        return;
    }

    s32 level = std::min(
        AC_LEVEL_NUM - 1,
        std::max(0, static_cast<s32>(static_cast<u32>(mario->m_BadgeAcDifficult - mario->m_BadgeAcEasy) + AC_LEVEL_NORMAL)));
    s32 cFrames = counterFrames[level];
    s32 gFrames = guardFrames[level];
    s32 cMash = counterMashFrames[level];
    s32 gMash = guardMashFrames[level];

    {
        unit::BTLUNIT* u = mario;
        bool canGuard = u->m_Kind != "UNITKIND_MARIO_KOURA" && u->m_Status.m_SleepTurn == 0 &&
                        u->m_Status.m_StopTurn == 0 && u->m_Status.m_FreezeTurn == 0 &&
                        u->m_Status.m_KoTurn == 0 && !(u->m_StatusFlags & unit::STATUSFLAG_TURN) &&
                        u->m_Hp > 0 && !(u->m_Attribute & unit::UNITATTR_KouraGuardEnable);

        // An attack that missed or that the unit avoided leaves it free to guard.
        u32 avoidCode = static_cast<u8>(u->m_DamageCode) - BTL_CODE_AVOID_LUCKY;
        bool avoided = avoidCode < BTL_CODE_AVOID_MISS - BTL_CODE_AVOID_LUCKY + 1;
        StepGuardTime(ac->m_MarioCounterMashTime);
        StepGuardTime(ac->m_MarioGuardMashTime);

        bool cancelGuard = false;
        bool active;
        if (!IsEventActive(u->m_DamageEventContext)) {
            active = canGuard;
        } else {
            cancelGuard = (u->m_UnitFlags & unit::UNITFLAG_DAMAGE_CANCEL_GUARD) != 0;
            active = (cancelGuard || avoided) && canGuard;
        }

        if (active && !(ac->m_MarioCounterMashTime > 0.0f) && !(ac->m_MarioGuardMashTime > 0.0f)) {
            if (ac->m_MarioCounterTime > 0.0f) {
                ac->m_MarioCounterTime -= pouch::g_PouchData->fieldTimeStep;
                if (ac->m_MarioCounterTime <= 0.0f) {
                    ac->m_MarioCounterMashTime =
                        cancelGuard ? static_cast<f32>(cMash) * 0.5f : static_cast<f32>(cMash);
                    if (!IsRunningEventInline(u->m_DataEventChildContext)) {
                        bool running = IS_RUNNING_EVENT(u->m_DamageEventContext);
                        if (avoided || !running) {
                            if (u->m_StatusFlags & unit::STATUSFLAG_DEFEND) {
                                u->getBodyParts()->changePoseType(POSETYPE_DMG_AC_DEFENCE_SUCCESS);
                            } else {
                                s32 flags = u->m_UnitFlags;
                                unit::UNITPARTS* parts = u->findBodyParts();
                                if (flags & unit::UNITFLAG_Drain_Pose) {
                                    parts->changePoseType(POSETYPE_DMG_DRAIN);
                                } else {
                                    parts->m_AnimeFlags = (parts->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) |
                                                          disp::BTL_ANMFLG_CHANGE_TRG;
                                    parts->m_MotionSpeed = 1.0f;
                                }
                            }
                        }
                    }
                }
            }
            if (ac->m_MarioGuardTime > 0.0f) {
                ac->m_MarioGuardTime -= pouch::g_PouchData->fieldTimeStep;
                if (ac->m_MarioGuardTime <= 0.0f) {
                    ac->m_MarioGuardMashTime =
                        cancelGuard ? static_cast<f32>(gMash) * 0.5f : static_cast<f32>(gMash);
                    SetPoseSpeedRateInline(u->findBodyParts(), 1.0f);
                    if (!(u->m_StatusFlags & unit::STATUSFLAG_DEFEND)) {
                        bool running = IS_RUNNING_EVENT(u->m_DamageEventContext);
                        if ((avoided || !running) && !(u->m_UnitFlags & unit::UNITFLAG_Drain_Pose)) {
                            unit::UNITPARTS* body = u->getBodyParts();
                            body->m_AnimeFlags =
                                (body->m_AnimeFlags & ~(unit::ANIME_FLAGS_TABLE_MASK |
                                                        disp::BTL_ANMFLG_FORCE_POSE_CHANGE)) |
                                (disp::BTL_ANMFLG_CHANGE_TRG | disp::BTL_ANMFLG_FORCE_POSE_CHANGE);
                            body->m_MotionSpeed = 1.0f;
                        }
                    }
                }
            }
            if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_GUARD) {
                bool counterEnabled = true;
                bool guardEnabled = true;
                if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                    if (g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_GUARD) {
                        counterEnabled = false;
                    } else if (g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_COUNTER) {
                        guardEnabled = false;
                    }
                }
                if (IsMessageOpenInline(g_BattleWork->m_UIManager->getUI<ui::UIMessage>())) {
                    guardEnabled = false;
                    counterEnabled = false;
                } else {
                    for (msg::Message& msg : msg::g_Manager->m_Messages) {
                        if (!msg.isSmallTalk()) {
                            guardEnabled = false;
                            counterEnabled = false;
                            break;
                        }
                    }
                }
                if (ac->m_GuardLectureMode || ac->m_CounterLectureMode) {
                    if (g_BattleWork->m_UIManager->getUI<ui::UIGuard>()->isReady()) {
                        g_BattleWork->m_UIManager->getUI<ui::UIGuard>()->start();
                    }
                    guardEnabled = ac->m_GuardLectureMode;
                    counterEnabled = ac->m_CounterLectureMode;
                }
                if (ac->m_GuardButtonMode || ac->m_CounterButtonMode) {
                    if (g_BattleWork->m_UIManager->getUI<ui::UIGuard>()->isReady()) {
                        g_BattleWork->m_UIManager->getUI<ui::UIGuard>()->start();
                    }
                }
                if (IsWindowClosed(ac->m_MarioGuardTime, ac->m_MarioCounterTime) &&
                    IsGuardPress(counterEnabled, BTLPAD_B)) {
                    ac->m_MarioCounterTime = static_cast<f32>(cFrames);
                    ac->m_MarioCounterFrames = static_cast<f32>(defenceMash);
                    if (!IsContextRunning(u->m_DataEventChildContext.get())) {
                        KILL_EVENT(u->m_DamageEventContext);
                        u->m_RotDir = 0.0f;
                    }
                    u->getBodyParts()->changePoseTypeForceHold(POSETYPE_AVOID_COUNTER_AC);
                }
                if (IsWindowOpenable(ac->m_MarioGuardTime, ac->m_MarioCounterTime) &&
                    IsGuardPress(guardEnabled, BTLPAD_A)) {
                    ac->m_MarioGuardTime = static_cast<f32>(gFrames);
                    ac->m_MarioGuardFrames = static_cast<f32>(defenceMash);
                    KILL_EVENT(u->m_DamageEventContext);
                    if (!(u->m_UnitFlags & unit::UNITFLAG_Drain_Pose)) {
                        u->getBodyParts()->changePoseTypeForce(POSETYPE_DMG_AC_DEFENCE_SUCCESS);
                        u->getBodyParts()->setPoseSpeedRate(3.0f);
                        u->m_RotDir = 0.0f;
                    }
                }
            }
        }
    }

    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* u = g_BattleWork->m_Units[i];
        if (u != nullptr && !(u->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
            u->m_KindId == UNITKIND_PARTY && u->m_Belong == unit::BTL_BELONG_PLAYER) {
            bool canGuard = u->m_Kind != "UNITKIND_MARIO_KOURA" && u->m_Status.m_SleepTurn == 0 &&
                            u->m_Status.m_StopTurn == 0 && u->m_Status.m_FreezeTurn == 0 &&
                            u->m_Status.m_KoTurn == 0 && !(u->m_StatusFlags & unit::STATUSFLAG_TURN) &&
                            u->m_Hp > 0 && !(u->m_Attribute & unit::UNITATTR_KouraGuardEnable);

            // An attack that missed or that the unit avoided leaves it free to guard.
            u32 avoidCode = static_cast<u8>(u->m_DamageCode) - BTL_CODE_AVOID_LUCKY;
            bool avoided = avoidCode < BTL_CODE_AVOID_MISS - BTL_CODE_AVOID_LUCKY + 1;
            StepGuardTime(ac->m_PartyCounterMashTime);
            StepGuardTime(ac->m_PartyGuardMashTime);

            bool cancelGuard = false;
            bool active;
            if (!IsEventActive(u->m_DamageEventContext)) {
                active = canGuard;
            } else {
                cancelGuard = (u->m_UnitFlags & unit::UNITFLAG_DAMAGE_CANCEL_GUARD) != 0;
                active = (cancelGuard || avoided) && canGuard;
            }

            if (active && !(ac->m_PartyCounterMashTime > 0.0f) && !(ac->m_PartyGuardMashTime > 0.0f)) {
                if (ac->m_PartyCounterTime > 0.0f) {
                    ac->m_PartyCounterTime -= pouch::g_PouchData->fieldTimeStep;
                    if (ac->m_PartyCounterTime <= 0.0f) {
                        ac->m_PartyCounterMashTime =
                            cancelGuard ? static_cast<f32>(cMash) * 0.5f : static_cast<f32>(cMash);
                        if (!IsRunningEventInline(u->m_DataEventChildContext)) {
                            bool running = IS_RUNNING_EVENT(u->m_DamageEventContext);
                            if (avoided || !running) {
                                if (u->m_StatusFlags & unit::STATUSFLAG_DEFEND) {
                                    u->getBodyParts()->changePoseType(POSETYPE_DMG_AC_DEFENCE_SUCCESS);
                                } else {
                                    s32 flags = u->m_UnitFlags;
                                    unit::UNITPARTS* parts = u->findBodyParts();
                                    if (flags & unit::UNITFLAG_Drain_Pose) {
                                        parts->changePoseType(POSETYPE_DMG_DRAIN);
                                    } else {
                                        parts->m_AnimeFlags = (parts->m_AnimeFlags & ~unit::ANIME_FLAGS_TABLE_MASK) |
                                                              disp::BTL_ANMFLG_CHANGE_TRG;
                                        parts->m_MotionSpeed = 1.0f;
                                    }
                                }
                            }
                        }
                    }
                }
                if (ac->m_PartyGuardTime > 0.0f) {
                    ac->m_PartyGuardTime -= pouch::g_PouchData->fieldTimeStep;
                    if (ac->m_PartyGuardTime <= 0.0f) {
                        ac->m_PartyGuardMashTime =
                            cancelGuard ? static_cast<f32>(gMash) * 0.5f : static_cast<f32>(gMash);
                        SetPoseSpeedRateInline(u->findBodyParts(), 1.0f);
                        if (!(u->m_StatusFlags & unit::STATUSFLAG_DEFEND)) {
                            bool running = IS_RUNNING_EVENT(u->m_DamageEventContext);
                            if ((avoided || !running) && !(u->m_UnitFlags & unit::UNITFLAG_Drain_Pose)) {
                                unit::UNITPARTS* body = u->getBodyParts();
                                body->m_AnimeFlags =
                                    (body->m_AnimeFlags & ~(unit::ANIME_FLAGS_TABLE_MASK |
                                                            disp::BTL_ANMFLG_FORCE_POSE_CHANGE)) |
                                    (disp::BTL_ANMFLG_CHANGE_TRG | disp::BTL_ANMFLG_FORCE_POSE_CHANGE);
                                body->m_MotionSpeed = 1.0f;
                            }
                        }
                    }
                }
                if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_GUARD) {
                    bool guardEnabled = true;
                    bool counterEnabled = true;
                    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                        if (g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_GUARD) {
                            counterEnabled = false;
                        } else if (g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_COUNTER) {
                            guardEnabled = false;
                        }
                    }
                    if (IsMessageOpenInline(g_BattleWork->m_UIManager->getUI<ui::UIMessage>())) {
                        guardEnabled = false;
                        counterEnabled = false;
                    } else {
                        for (msg::Message& msg : msg::g_Manager->m_Messages) {
                            if (!msg.isSmallTalk()) {
                                guardEnabled = false;
                                counterEnabled = false;
                                break;
                            }
                        }
                    }
                    if (IsWindowClosed(ac->m_PartyGuardTime, ac->m_PartyCounterTime) &&
                        IsGuardPress(counterEnabled, BTLPAD_B)) {
                        ac->m_PartyCounterTime = static_cast<f32>(cFrames);
                        ac->m_PartyCounterFrames = static_cast<f32>(defenceMash);
                        if (!IsContextRunning(u->m_DataEventChildContext.get())) {
                            KILL_EVENT(u->m_DamageEventContext);
                            u->m_RotDir = 0.0f;
                        }
                        u->getBodyParts()->changePoseTypeForceHold(POSETYPE_AVOID_COUNTER_AC);
                    }
                    if (IsWindowOpenable(ac->m_PartyGuardTime, ac->m_PartyCounterTime) &&
                        IsGuardPress(guardEnabled, BTLPAD_A)) {
                        ac->m_PartyGuardTime = static_cast<f32>(gFrames);
                        ac->m_PartyGuardFrames = static_cast<f32>(defenceMash);
                        KILL_EVENT(u->m_DamageEventContext);
                        if (!(u->m_UnitFlags & unit::UNITFLAG_Drain_Pose)) {
                            u->getBodyParts()->changePoseTypeForce(POSETYPE_DMG_AC_DEFENCE_SUCCESS);
                            u->getBodyParts()->setPoseSpeedRate(3.0f);
                            u->m_RotDir = 0.0f;
                        }
                    }
                }
            }
            break;
        }
    }
}

void BattleActionCommandDeclareACResult(ACWork* ac, data::WEAPON* weapon, s32 result) {
    if (result == -1) {
        g_BattleWork->m_Audience->declareACBad(weapon);
        return;
    }
    // The bonus of the action command, by its result.
    AudienceApInfoReport& report = g_BattleWork->m_Audience->m_ApInfoReport;
    report.m_Weapon = weapon;
    f32 rate = result * 0.25f + 0.5f;
    report.m_AcSuccessRate = rate * weapon->m_AcSuccessRate;
    report.m_AcSuccessBonus = rate * weapon->m_AcSuccessBonus;
    report.m_AcSuccessWork = weapon->m_AcSuccessWork;
    report.m_BingoRate = weapon->m_BingoRate;
    AudienceWork* audience = g_BattleWork->m_Audience;
    s32 num = 0;
    s64 i = 0;
    const AudienceMember* member = audience->m_Members;
    while (i < AUDIENCE_MAX) {
        bool counted = false;
        if ((member->m_Flags & AUDIENCE_FLAG_FREE_MASK) == audience::BATTLE_AUDIENCE_FLAG_ENABLE && member->m_ItemOnIndex == -1) {
            counted = static_cast<u32>(member->m_Status) <= audience::AUDIENCE_STATUS_WAIT_JUMP;
        }
        num += counted;
        member++;
        i++;
    }
    if (num != 0) {
        audience->joy(100, 0, 0, 0);
        audience->soundCheer();
    }
    audience->m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD;
}

/**
 * How often the guard's keys (A and B) were pressed in the last `frames` frames; for the counter, B is tested
 * first.
 */
static inline s32 CountCounterKeys(ACWork* ac, s32 frames) {
    s32 count = 0;
    for (s32 i = 0; i < frames; i++) {
        u32 pressed = ac->m_GuardInput.m_KeyHistory[i];
        count += (pressed & BTLPAD_B) != 0;
        count += (pressed & BTLPAD_A) != 0;
    }
    return count;
}

/** How often one of `keys` was pressed in the last `frames` frames. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) s32 CountGuardKeys(ACWork* ac, s32 frames, u32 keys) {
    s32 count = 0;
    for (s32 i = 0; i < frames; i++) {
        u32 pressed = ac->m_GuardInput.m_KeyHistory[i];
        if (keys & BTLPAD_A) {
            count += (pressed & BTLPAD_A) != 0;
        }
        if (keys & BTLPAD_B) {
            // FAKE: the annotation keeps the compiler from adding the two keys up in another order.
            count += (__builtin_annotation(pressed, "fake") & BTLPAD_B) != 0;
        }
    }
    return count;
}

s32 BattleActionCommandCheckDefence(ACWork* ac, unit::BTLUNIT* unit, data::WEAPON* weapon) {
    data::g_WeaponACTable.Find("MARIO_WEAPON_DEFENCE");
    // The counter window's frames by difficulty.
    s32 counterFrames[AC_LEVEL_NUM];
    // FAKE: `Find` written out, with the name's hash in the first word of counterFrames: in the original the two share
    // their place on the stack.
    u32& hash = reinterpret_cast<u32&>(counterFrames[0]);
    const snd::fnd::StringFind<data::WeaponAC>& table = data::g_WeaponACTable;
    data::WeaponAC* counterAC = nullptr;
    if (table.m_Sorted != nullptr) {
        hash = snd::fnd::CalcCrc32("MARIO_WEAPON_COUNTER", 0);
        counterAC = (*table.Search(table.m_Sorted, table.m_Count, hash, "MARIO_WEAPON_COUNTER", 0))->m_Data;
    }
    for (s32 i = 0; i < AC_LEVEL_NUM; i++) {
        counterFrames[i] = counterAC->m_Params[i][0];
    }
    ac->m_ResultACDefence = 0;
    // FAKE: the table's address through an annotation and an assumption that says nothing new, so that it is worked out
    // once, here, as in the original.
    uintptr_t frameAddress = __builtin_annotation(reinterpret_cast<uintptr_t>(counterFrames), "fake");
    __builtin_assume(frameAddress != 0);
    const s32* frameTable = reinterpret_cast<const s32*>(frameAddress);
    ACGuardWindow* window = GetGuardWindow(ac, unit);
    // FAKE: hides the address, so that the fields are read straight from it, as in the original.
    FAKE_VALUE(window);
    s32 level = std::min(
        AC_LEVEL_NUM - 1,
        std::max(0, static_cast<s32>(static_cast<u32>(unit->m_BadgeAcDifficult - unit->m_BadgeAcEasy) + AC_LEVEL_NORMAL)));
    s32 result = 0;
    if (!ac->m_GuardLectureMode && weapon->m_CounterAllowed != 0) {
        if (ac->m_AutoSuccessCount > 0) {
            ac->m_AutoSuccessCount--;
            result = ac::DFACRESULT_COUNTER;
            goto done;
        }
        if (!(window->m_CounterTime <= 0.0f)) {
            result = ac::DFACRESULT_COUNTER;
            goto done;
        }
        // A press in the counter window's frames that missed it is a mash.
        s32 frames = frameTable[level];
        if (frames > 0 && CountCounterKeys(g_BattleWork->m_AC, frames) > 0) {
            result = ac::DFACRESULT_FAILED_EARLY;
        } else {
            result = ac::DFACRESULT_FAILED_LATE;
        }
        ac->m_ResultACDefence = result;
    }
    if (ac->m_CounterLectureMode) {
        goto clear;
    }
    if (ac->m_AutoSuccessCount > 0) {
        ac->m_AutoSuccessCount--;
        result = ac::DFACRESULT_SUCCESS;
    } else if (!(window->m_GuardTime <= 0.0f)) {
        result = ac::DFACRESULT_SUCCESS;
    } else {
        // FAKE: the last key of the last frame is counted after the three cases, as in the original.
        const s32 lastFrame = AC_GUARD_KEY_HISTORY_MAX - 1;
        u32 last;
        s32 count;
        // In the action command master's guard and counter lectures only their own button counts.
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) &&
            g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_GUARD) {
            count = CountGuardKeys(g_BattleWork->m_AC, lastFrame, BTLPAD_A);
            last = g_BattleWork->m_AC->m_GuardInput.m_KeyHistory[lastFrame] / BTLPAD_A;
        } else if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) &&
                   g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_COUNTER) {
            count = CountGuardKeys(g_BattleWork->m_AC, lastFrame, BTLPAD_B);
            last = g_BattleWork->m_AC->m_GuardInput.m_KeyHistory[lastFrame] / BTLPAD_B;
        } else {
            count = CountGuardKeys(g_BattleWork->m_AC, lastFrame, BTLPAD_A | BTLPAD_B);
            count += (g_BattleWork->m_AC->m_GuardInput.m_KeyHistory[lastFrame] & BTLPAD_A) != 0;
            last = g_BattleWork->m_AC->m_GuardInput.m_KeyHistory[lastFrame] / BTLPAD_B;
        }
        count = static_cast<s32>(last & 1) + count;
        // FAKE: the annotation keeps the tests for more than one key and for one apart, as in the original.
        if (count > 1) {
            result = ac::DFACRESULT_FAILED_EARLY;
        } else {
            result = __builtin_annotation(count, "fake") == 1 ? ac::DFACRESULT_FAILED_EARLY : ac::DFACRESULT_FAILED_LATE;
        }
    }
done:
    ac->m_ResultACDefence = result;
clear:
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    return result;
}

void BattleACResetGuardWait(ACWork* ac, unit::BTLUNIT* unit) {
    if (unit->m_KindId == UNITKIND_MARIO) {
        if (ac->m_MarioGuardTime > 0.0f) {
            ac->m_MarioGuardTime = ac->m_MarioGuardFrames;
        }
        if (ac->m_MarioCounterTime > 0.0f) {
            ac->m_MarioCounterTime = ac->m_MarioCounterFrames;
        }
    } else if (unit->m_KindId == UNITKIND_PARTY) {
        if (ac->m_PartyGuardTime > 0.0f) {
            ac->m_PartyGuardTime = ac->m_PartyGuardFrames;
        }
        if (ac->m_PartyCounterTime > 0.0f) {
            ac->m_PartyCounterTime = ac->m_PartyCounterFrames;
        }
    }
}

/**
 * The guard result of a unit whose press came too early: ac::DFACRESULT_FAILED_EARLY (the mash time
 * starting again) while one of its windows is kept shut, else ac::DFACRESULT_FAILED_LATE.
 */
static inline void ResetGuardResult(ACWork* ac, unit::BTLUNIT* unit) {
    ac->m_ResultACDefence = ac::DFACRESULT_FAILED_LATE;
    if (unit->m_KindId == UNITKIND_MARIO) {
        if (ac->m_MarioGuardMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_MarioGuardMashTime = 1.0f;
        }
        if (ac->m_MarioCounterMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_MarioCounterMashTime = 1.0f;
        }
    } else if (unit->m_KindId == UNITKIND_PARTY) {
        if (ac->m_PartyGuardMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_PartyGuardMashTime = 1.0f;
        }
        if (ac->m_PartyCounterMashTime > 0.0f) {
            ac->m_ResultACDefence = ac::DFACRESULT_FAILED_EARLY;
            ac->m_PartyCounterMashTime = 1.0f;
        }
    }
}

void BattleACCheckGuardMash(ACWork* ac, unit::BTLUNIT* unit) {
    if (ac->m_ResultACDefence == ac::DFACRESULT_SUCCESS || ac->m_ResultACDefence == ac::DFACRESULT_COUNTER) {
        return;
    }
    ResetGuardResult(ac, unit);
}

/** Judges a guard whose press came too early (ResetGuardResult, for the other files). */
void BattleACResetGuardResult(ACWork* ac, unit::BTLUNIT* unit) {
    ResetGuardResult(ac, unit);
}

}  // namespace btl
}  // namespace wld
