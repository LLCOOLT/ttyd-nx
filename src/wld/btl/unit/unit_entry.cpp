// The battle unit entry, 0x710071690c (13.0 KB).

#include <cstdio>
#include <cstring>
#include <new>

#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace btl {
namespace unit {

inline void InvalidateContext(as::ContextHandle& handle) {
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    handle.m_Serial = 0;
    handle.m_Ptr = nullptr;
}

inline void BTLUNIT::clear() {
    m_Id = 0;
    m_KindBase = "";
    m_DataKindId = 0;
    m_KindMonosiri = "";
    m_Kind = "UNITKIND_NULL";
    m_KindId = 0;
    m_Belong = 0;
    m_Rank = 0;
    m_PartyNumber = -1;
    std::memset(&m_FixData, 0, offsetof(BTLUNIT, pad_2b8) - offsetof(BTLUNIT, m_FixData));

    m_HomePosition = math::Vec3::Zero();
    m_Position = math::Vec3::Zero();
    m_Pos2e0 = math::Vec3::Zero();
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
    m_MaxHp = 0;
    m_BaseMaxHp = 0;
    m_Hp = 0;
    m_MaxFp = 0;
    m_BaseMaxFp = 0;
    m_Fp = 0;
    m_StatusMg = 1.0f;
    m_BaseStatusMg = 1.0f;
    std::memset(&m_Status, 0,
                sizeof(m_Status) + sizeof(m_DispStatus) + sizeof(m_PrevStatus) + sizeof(m_StatusFlags) + sizeof(m_ProtectId));
    m_Regist = nullptr;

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
    m_JumpAngle = 0.0f;
    m_JumpAngleSpeed = 0.0f;
    m_JumpY = 0.0f;
    m_MoveMode = 0;

    m_JumpSound = nullptr;
    m_LandSound = nullptr;
    m_JumpSoundName[0] = '\0';
    m_LandSoundName[0] = '\0';

    m_HpGaugeMode = 0;
    m_HpGaugeFlags = 0;
    m_HpGaugeTimer = 0.0f;
    m_HpGaugeTime = 0;
    m_HpGaugeDelayTimer = 0.0f;
    m_HpGaugeDelayTime = 0;
    m_HpGaugeFrom = 0;
    m_HpGaugeTo = 0;
    m_HpGaugeRateTo = 0.0f;
    m_HpGaugeRateFrom = 0.0f;
    m_TalkSound[0] = '\0';

    for (s32 i = 0; i < UNIT_WORK_MAX; i++) {
        m_UnitWork[i] = UnitWork(0);
        m_UnitWorkVec3[i] = math::Vec3();
        m_UnitWorkVoiceHandle[i].Invalidate();
        m_UnitWorkItemHandle[i].set(nullptr);
        m_UnitWorkEffectHandle[i].set(nullptr);
        m_UnitWorkEftHandle[i].m_Effect = nullptr;
    }

    std::memset(&m_DamageParts, 0, offsetof(BTLUNIT, m_TurnClearValue) - offsetof(BTLUNIT, m_DamageParts));
    m_AttackWeaponId = "";
    m_DamageWeaponId = "";

    m_WaitEvent.m_Name[0] = '\0';
    m_UnisonPhaseEvent.m_Name[0] = '\0';
    m_PhaseEvent.m_Name[0] = '\0';
    m_AttackEvent.m_Name[0] = '\0';
    m_ConfusionEvent.m_Name[0] = '\0';
    m_DamageEvent.m_Name[0] = '\0';
    m_EntryEvent.m_Name[0] = '\0';
    m_CeilFallEvent.m_Name[0] = '\0';
    m_ActEndEvent.m_Name[0] = '\0';
    m_DataEventSerial = 100;
    m_TalkPoseName[0] = '\0';
    m_StayPoseName[0] = '\0';
    m_AnimeAutoBlendFrame = 30.0f;
    m_AnimeAutoBlendPoseName[0] = '\0';

    m_DamageUnitId = -1;
    m_ScriptRes.set(nullptr);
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

    InvalidateContext(m_DataEventChildContext);
    m_ActWork = 0;
    m_TalkBodyId = -1;
    m_TalkPose = nullptr;
    m_StayPose = nullptr;
    m_AnimeAutoBlendEnabled = false;
    m_AnimeAutoBlendFirst = false;
    m_AnimeAutoBlend = false;
    m_AnimeAutoBlendCount = 0;
    m_AnimeAutoBlendPose = nullptr;

    std::memset(&m_BadgePinchDeLucky, 0, offsetof(BTLUNIT, m_PossessionItem) - offsetof(BTLUNIT, m_BadgePinchDeLucky));
    m_PossessionItem = "ITEM_NULL";
    m_PossessionItemIcon.set(nullptr);
    m_HeldItem = "ITEM_NULL";
    m_StolenItem = "ITEM_NULL";
    m_StolenItemIcon.set(nullptr);
    std::memset(&m_ItemList, 0, offsetof(BTLUNIT, m_MoveColorLvTarget) - offsetof(BTLUNIT, m_ItemList));
    m_MoveColorLvTarget = 0.0f;
    m_MoveColorLv = 0.0f;
    m_KindWork = nullptr;
    m_KindWorkFree = nullptr;

    m_FreezeStarted = false;
    m_FreezeBreak = false;
    m_Big = false;
    m_Small = false;
    m_Effect1740.set(nullptr);
    m_SleepEffect.set(nullptr);
    m_FireEffect.set(nullptr);
    m_FreezeEffect.set(nullptr);
    m_FreezeDelay = 0.0f;
    m_BiribiriEffect.set(nullptr);
    m_HideEffect.set(nullptr);
    m_BurnDamageFlameState = 0;
    m_BurnDamageFlameActive = 0;
    m_BurnDamageFlameTime = 0.0f;
    m_BurnDamageFlameScale = 0.0f;
    m_BurnDamageFlameEffect.set(nullptr);
    m_BurnDamageSound.Invalidate();
    m_BurnDamageVib.Invalidate();
    m_BigSmokeEffect.set(nullptr);
    m_SmallSmokeEffect.set(nullptr);
    m_Effect18b0.set(nullptr);
    m_TuyotuyoEffect.set(nullptr);
    m_TuyotuyoEffectTime = 0.0f;
    m_YowayowaEffect.set(nullptr);
    m_YowayowaEffectTime = 0.0f;

    std::memset(&m_StatusIconWork, 0,
                offsetof(BTLUNIT, m_StatusChangeSerial) + sizeof(m_StatusChangeSerial) -
                    offsetof(BTLUNIT, m_StatusIconWork));
    std::memset(&m_AttackCount, 0, offsetof(BTLUNIT, m_SoundSignalAddName) - offsetof(BTLUNIT, m_AttackCount));
    m_SoundSignalAddName = "";
}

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
    m_FaceDirection = 0;
    m_RotDir = 0.0f;
    m_Vec130 = math::Vec3::Zero();
    std::memset(pad_140, 0, sizeof(pad_140));
    m_MoveMode = 0;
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
    std::memset(&m_Unknown4d0, 0, offsetof(UNITPARTS, pad_4ec) - offsetof(UNITPARTS, m_Unknown4d0));

    for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
        m_BlurWork[i].flags = 0;
        m_BlurWork[i].mtx = math::Mtx43::Identity();
        m_BlurWork[i].alpha = 0.0f;
        m_BlurWork[i].rotation = 0.0f;
        std::memset(m_BlurWork[i].blurColor, 0, sizeof(m_BlurWork[i].blurColor));
        m_BlurWork[i].pose = "";
        m_BlurWork[i].anime = "";
        m_BlurWork[i].pose2 = "";
        m_BlurWork[i].anime2 = "";
        m_BlurWork[i].frame = 0.0f;
        m_BlurModels[i].set(nullptr);
    }

    m_BaseRed = 0;
    m_BaseGreen = 0;
    m_BaseBlue = 0;
    m_Alpha = 0;
    m_Red = 0;
    m_Green = 0;
    m_Blue = 0;
    std::memset(pad_9e7, 0, sizeof(pad_9e7));
    m_FirstDisp = false;
    m_SoundSignalDisabled = false;
    m_BlurWork[4].frame = 0.0f;
    m_Model.set(nullptr);
    std::memset(pad_9c0, 0, 4);
    m_EntryIndex = 0;
    m_Unknown9f0 = 0;
    m_BarrelBombHitLeft = 50.0f;
    m_BarrelBombHitRight = 50.0f;
    m_SetupReady = false;
}

// 0x710071690c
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

    void* mem = g_UnitPool.Alloc();
    std::memset(mem, 0, sizeof(BTLUNIT));
    BTLUNIT* unit = new (mem) BTLUNIT();
    unit->clear();

    g_BattleWork->m_Units[id] = unit;
    unit->m_Id = id;

    unit->m_FixData = data::g_UnitFixDataTable.Find(entry->m_Name);
    unit->m_DataTable = unit->m_FixData->m_DataTable;
    unit->m_UnitData = data::g_UnitDataTable.Find(unit->m_FixData->m_BasicParam);
    unit->m_Kind = unit->m_UnitData->m_Name;
    unit->m_DataKindId = unit->m_UnitData->m_KindId;
    unit->m_KindMonosiri = unit->m_UnitData->m_Name;
    unit->m_KindId = unit->m_UnitData->m_KindId;

    g_BattleWork->m_UIManager->getUI<ui::UIStatusIcon>();
    unit->m_StatusIconWork =
        new (g_BattleAllocator.Allocate(sizeof(ui::StatusIconWork), 0x20)) ui::StatusIconWork();
    unit->m_StatusChangeSerial = 0;
    for (s32 i = 0; i < 6; i++) {
        StatusChangeInfo& info = unit->m_StatusChangeInfo[i];
        info.m_Status = -1;
        std::memset(&info.m_Strength, 0, offsetof(StatusChangeInfo, m_Changed) - offsetof(StatusChangeInfo, m_Strength));
    }
    unit->m_PartyNumber = -1;

    unit->m_Belong = entry->m_Alliance;
    unit->m_Rank = unit->m_UnitData->m_Level;
    if (unit->m_KindId == KIND_ID_MARIO || unit->m_KindId == KIND_ID_PARTY) {
        unit->m_Rank = static_cast<u8>(pouch::g_PouchData->level);
    }

    unit->m_UnisonPhaseEvent.m_Func = UnitWork(0);
    unit->m_PhaseEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_PhaseEventContext);
    unit->m_WaitEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_WaitEventContext);
    unit->m_AttackEvent.m_Func = UnitWork(0);
    InvalidateContext(unit->m_AttackEventContext);

    unit->m_MovePhase = entry->m_AttackPhase;
    const math::Vec3 entryPos(entry->m_Position);
    unit->m_Position = entryPos;
    SetPositionKeep(unit->m_Pos2e0, entry->m_Position.get_x(), entry->m_Position.get_y(), entry->m_Position.get_z());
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
    unit->m_Token = 0;
    unit->m_HpGaugeMode = 0;
    unit->m_HpGaugeFrom = unit->m_Hp;
    unit->m_HpGaugeTo = unit->m_Hp;
    unit->m_HpGaugeRateTo = static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp);
    unit->m_HpGaugeRateFrom = unit->m_HpGaugeRateTo;
    unit->m_StatusMg = 1.0f;
    unit->m_BaseStatusMg = 1.0f;
    unit->m_StatusFlags = 0;
    unit->m_ProtectId = -1;
    unit->m_HpGaugeTimer = 0.0f;
    unit->m_HpGaugeTime = 20;
    unit->m_HpGaugeDelayTimer = 0.0f;
    unit->m_HpGaugeDelayTime = 50;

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

    unit->m_Attribute = unit->m_FixData->m_Flags;
    unit->m_Regist = data::g_RegistTable.Find(unit->m_FixData->m_RegistStatus);
    unit->m_MaxMoveCount = 1;
    unit->m_MoveCount = 1;
    unit->m_MoveDirection = 0;
    unit->m_FaceDirection = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;

    for (s32 i = 0; i < 4; i++) {
        unit->m_UnitWork[i] = UnitWork(entry->m_UnitWork[i]);
    }

    s32 partCount = unit->m_FixData->m_Group;
    const data::UNITPARTSFIXDATA* partsFix = data::g_UnitPartsFixDataTable.Find(unit->m_FixData->m_Parts);

    UNITPARTS* prev = nullptr;
    s32 partIndex = 0;
    do {
        void* partMem = g_PartsPool.Alloc();
        std::memset(partMem, 0, sizeof(UNITPARTS));
        UNITPARTS* parts = new (partMem) UNITPARTS();
        parts->clear();

        if (prev != nullptr) {
            prev->m_Next = parts;
        }
        unit->m_PartsTable[partIndex] = parts;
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

        const data::UNITPARTSFIXDATA* pf = parts->m_Data;
        parts->m_Width = pf->m_Width;
        parts->m_Height = pf->m_Height;
        parts->m_MoveDirection = 0;
        parts->m_ShadowScale = 1.0f;
        parts->m_FaceDirection = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;

        parts->m_OffsetPos.set_x(pf->m_PosOffset.get_x());
        parts->m_OffsetPos.set_y(pf->m_PosOffset.get_y());
        parts->m_OffsetPos.set_z(pf->m_PosOffset.get_z());
        parts->m_BaseRotate = math::Vec3();
        parts->m_Rotate = math::Vec3();
        parts->m_RotateOffset = math::Vec3();
        parts->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        parts->m_BaseScale = math::Vec3(1.0f, 1.0f, 1.0f);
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
        parts->m_Unknown4d0 = 0;
        parts->m_DispMode = 0;
        parts->m_PoseSpeedRate = 1.0f;
        parts->m_PoseFrameRate = 1.0f;
        parts->m_Model.set(nullptr);
        parts->m_EntryIndex = -1;
        parts->m_FirstDisp = true;
        parts->m_Name = parts->m_Data->m_Name;

        prev = parts;
        partsFix++;
        partIndex++;
    } while (partIndex < partCount);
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
        res::PushCategory(1);
        char path[0x100];
        std::sprintf(path, "contents:/script/wld/btl/unit/%s/%s.bin", scriptDir, scriptFile);
        res::ResHandle loaded = res::g_ResManager->load<res::ResScript>(path);
        res::g_ResManager->popCategory();
        unit->m_ScriptRes = loaded;
    }

    unit->m_InitEventContext.reset();
    const char* initEvent = unit->m_FixData->m_InitEvent;
    if (initEvent != nullptr && unit->m_ScriptRes.get() != nullptr && HasEventFunction(unit->m_ScriptRes, initEvent)) {
        as::ContextHandle ctx = RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id,
                                             "initialize", unit->m_FixData->m_InitEvent, 0);
        ctx->m_BattleUnitId = unit->m_Id;
        unit->m_InitEventContext = ctx;
    }

    return unit;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
