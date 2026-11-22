#pragma once

// A battle unit (RTTI wld::btl::unit::BTLUNIT, derived from wld::HandlePtr): Mario, his partner,
// each enemy and the system units. The battle keeps them in BattleWork::m_Units, indexed by m_Id.
// Members are named after the btl::unit natives that read and write them.

#include <cstring>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/angle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"

namespace wld {
namespace btl {
namespace unit {

// BTLUNIT::m_KindId of the player's units.
const s32 KIND_ID_MARIO = 4;
const s32 KIND_ID_PARTY = 6;

}  // namespace unit

namespace data {

// One entry of a unit's data table: what the scripts get for index `m_Index` (the event to run,
// or a value).
struct BATTLEDATA {
    s32 m_Index;
    unit::UnitWork m_Data;
};

// The data tables by name (0x7102573d40); see unit_data.h.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEDATA> g_BattleDataTable;
// Adds a data table unless one has the name already (0x71004e2fc0).
void AddBattleData(const char* name, BATTLEDATA* data);

}  // namespace data

namespace unit {

// A script function the unit runs for an event (BTLUNIT::m_WaitEvent and the like): its name,
// copied, and the value naming it (a UNITWORK_STRING pointing at the name, or UNITWORK_INT 0
// for none).
struct UnitEvent {
    char m_Name[0x40];
    UnitWork m_Func;

    void set(const as::string& func) {
        strcpy(m_Name, func.c_str());
        m_Func.m_Value.str = m_Name;
        m_Func.m_Type = UNITWORK_STRING;
    }
};

// True while the context `handle` names runs (the event scripts of a unit).
inline bool IsEventRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        u32 index = context->m_HandleIndex;
        return index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == context;
    }
    return false;
}

// BTLUNIT::m_MoveMode: the move in progress.
enum MoveMode {
    MOVEMODE_NONE = 0,
    MOVEMODE_MOVE = 1,  // MovePosition
};

// A status change the unit announces (BTLUNIT::m_StatusChangeInfo).
struct StatusChangeInfo {
    s32 m_Status;  // -1: none
    u8 pad_4[0x20 - 0x4];
};

class BTLUNIT : public HandlePtr {
public:
    virtual ~BTLUNIT();

    // The part with id `id`: the first part when `id` is negative or the unit has one part,
    // null when no part has that id.
    UNITPARTS* getParts(s32 id) {
        UNITPARTS* parts = m_Parts;
        if (id < 0 || parts->m_Next == nullptr) {
            return parts;
        }
        for (; parts != nullptr; parts = parts->m_Next) {
            if (parts->getId() == id) {
                return parts;
            }
        }
        return nullptr;
    }

    // The body: the first part with PARTSATTR_Body (the first part when there is none). A unit
    // always has a part, and the body's id is in the list.
    UNITPARTS* getBodyParts() {
        s32 id = -1;
        UNITPARTS* body = m_Parts;
        do {
            if (body->m_Attribute & PARTSATTR_Body) {
                id = body->getId();
                break;
            }
            body = body->m_Next;
        } while (body != nullptr);
        UNITPARTS* parts = m_Parts;
        if (id < 0 || parts->m_Next == nullptr) {
            return parts;
        }
        while (parts->getId() != id) {
            parts = parts->m_Next;
        }
        return parts;
    }

    // The body (as getBodyParts), or null when no part has the body's id or the unit has no
    // part.
    UNITPARTS* findBodyParts() {
        s32 id = -1;
        for (UNITPARTS* parts = m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & PARTSATTR_Body) {
                id = parts->getId();
                break;
            }
        }
        return getParts(id);
    }

    // True while the unit is hidden, or is Vivian keeping the party in the shadows (her unit
    // work 4 counts the turns).
    bool isShadowGuard() const {
        if (m_Attribute & UNITATTR_Hide) {
            return true;
        }
        if (m_Kind == "UNITKIND_PARTY_VIVIAN" && m_UnitWork[4].getInt() > 0) {
            return true;
        }
        return false;
    }

    // True unless a status keeps the unit from acting this turn.
    bool canAct() const {
        return m_SleepTurn == 0 && m_StopTurn == 0 && m_FreezeTurn == 0 && m_KoTurn == 0 &&
               !(m_StatusFlags & STATUSFLAG_TURN);
    }

    // Adds `hp` up to the maximum and shows the gain on the HP gauge (an HPInfinity unit's gauge
    // does not move).
    void recoverHp(s32 hp) {
        s32 old = m_Hp;
        if (m_Attribute & UNITATTR_HPInfinity) {
            m_Hp = old + hp > m_MaxHp ? m_MaxHp : old + hp;
            return;
        }
        f32 time = m_HpGaugeTime;
        f32 delay = m_HpGaugeDelayTime;
        m_HpGaugeFrom = old;
        s32 now = old + hp > m_MaxHp ? m_MaxHp : old + hp;
        m_Hp = now;
        m_HpGaugeTo = now;
        m_HpGaugeFlags |= 1;
        m_HpGaugeTimer = time;
        m_HpGaugeDelayTimer = delay;
    }

    // Sets the HP, and starts the HP gauge there.
    void setHp(s16 hp) {
        m_Hp = hp;
        m_HpGaugeFrom = hp;
        m_HpGaugeTo = hp;
        f32 rate = static_cast<f32>(hp) / m_MaxHp;
        m_HpGaugeRateFrom = rate;
        m_HpGaugeRateTo = rate;
    }

    // Sets the rotation, each angle brought into [0, 360).
    void setRotate(f32 x, f32 y, f32 z) {
        x = ReviseAngle(x);
        if (x >= 360.0f) {
            x = 0.0f;
        }
        m_Rotate.set_x(x);
        y = ReviseAngle(y);
        if (y >= 360.0f) {
            y = 0.0f;
        }
        m_Rotate.set_y(y);
        z = ReviseAngle(z);
        if (z >= 360.0f) {
            z = 0.0f;
        }
        m_Rotate.set_z(z);
    }

    // Gives the unit a status for `turn` turns at `power`; a zero turn count clears it
    // (0x710071a98c).
    void setStatus(s32 type, s32 turn, s32 power);
    // The turns and power left of a status (0x710071a500).
    void getStatus(s32 type, s32* turn, s32* power);
    // The same for the status the unit had before the current one was given (0x710071a81c).
    void getPrevStatus(s32 type, s32* turn, s32* power);
    // The sound to play when the unit lands, for the ground it stands on ("" for none;
    // 0x710071c660). The name is built in a static buffer.
    const char* getLandSound();
    // The talk sound and the death sound of the unit's kind, "" for none (not in main: every
    // use is inlined).
    const char* getTalkSound() const;
    const char* getDeadSound() const;
    // Stops the wait event and starts it again from m_WaitEvent (0x710071fd70), or starts the
    // function `func` as the wait sub-event (0x710071ff40); the context running it.
    as::ContextHandle startWaitEvent();
    as::ContextHandle startWaitSubEvent(const char* func);
    // The Koopa shell guarding this unit, or null (0x710071c410).
    BTLUNIT* getGuardKoura();
    void clearAllStatus();          // 0x7100719be0
    void phaseEventStartDeclare();  // 0x710071fb60

    // Its index in BattleWork::m_Units.
    s32 m_Id;
    u8 pad_14[0x18 - 0x14];
    std::string m_KindBase;
    u8 pad_30[0x38 - 0x30];
    std::string m_KindMonosiri;
    // A UNITKIND_* name.
    std::string m_Kind;
    // KIND_ID_*
    s32 m_KindId;
    // BTL_BELONG_*
    s32 m_Belong;
    s32 m_Rank;
    s32 m_PartyNumber;
    u8 pad_78[0x80 - 0x78];
    data::UNITDATA* m_UnitData;
    // The first part; the others follow UNITPARTS::m_Next.
    UNITPARTS* m_Parts;
    u8 pad_90[0x288 - 0x90];
    // The unit's data table (ChangeDataTable), ended by an entry of index 0.
    const data::BATTLEDATA* m_DataTable;
    // UNITFLAG_*
    u32 m_UnitFlags;
    s32 m_MultiItemState;
    s32 m_MaxMoveCount;
    s32 m_MoveCount;
    s32 m_ThisTurnMaxMoveCount;
    u8 pad_2a4[0x2a8 - 0x2a4];
    s32 m_SwallowParam;
    // SWALLOWATTR_*
    s32 m_SwallowAttribute;
    u8 pad_2b0[0x2c0 - 0x2b0];
    math::Vec3 m_HomePosition;
    math::Vec3 m_Position;
    u8 pad_2e0[0x2f0 - 0x2e0];
    math::Vec3 m_DispOffset;
    math::Vec3 m_BaseRotate;
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_RotateOffsetCenter;
    math::Vec3 m_Scale;
    math::Vec3 m_BaseScale;
    math::Vec3 m_MsgOffset;
    math::Vec3 m_TogeOffset;
    math::Vec3 m_PositionItemBaseOffset;
    math::Vec3 m_PositionItemOffset;
    math::Vec3 m_StatusEffectOffset;
    math::Vec3 m_SleepEffectOffset;
    math::Vec3 m_FreezeEffectOffset;
    math::Vec3 m_FreezeEffectScale;
    math::Vec3 m_BiribiriEffectOffset;
    math::Vec3 m_ConfuseBikkuriOffset;
    s32 m_Width;
    s32 m_Height;
    s32 m_StatusIconOffsetX;
    s32 m_StatusIconOffsetY;
    s32 m_HPGaugeOffsetX;
    s32 m_HPGaugeOffsetY;
    u8 pad_418[0x420 - 0x418];
    math::Vec3 m_CutBaseOffset;
    f32 m_CutWidth;
    f32 m_CutHeight;
    u8 pad_438[0x440 - 0x438];
    math::Vec3 m_BintaHitOffset;
    math::Vec3 m_KissHitOffset;
    // UNITATTR_*
    u32 m_Attribute;
    s32 m_MaxHp;
    u8 pad_468[0x46c - 0x468];
    s32 m_Hp;
    s32 m_MaxFp;
    u8 pad_474[0x47c - 0x474];
    s32 m_Fp;
    u8 pad_480[0x484 - 0x480];
    f32 m_StatusMg;
    u8 pad_488[0x48c - 0x488];
    s32 m_SleepTurn;
    u8 pad_490[0x494 - 0x490];
    s32 m_StopTurn;
    u8 pad_498[0x4b4 - 0x498];
    s32 m_FreezeTurn;
    u8 pad_4b8[0x4d8 - 0x4b8];
    s32 m_OverTurnCount;
    u8 pad_4dc[0x500 - 0x4dc];
    s32 m_KoTurn;
    u8 pad_504[0x624 - 0x504];
    // STATUSFLAG_*
    u32 m_StatusFlags;
    // The unit guarding this one.
    s32 m_ProtectId;
    // The turns the partner's skill and item commands stay disabled (DisablePartyCommand).
    s32 m_SkillDisableTurn;
    s32 m_ItemDisableTurn;
    u8 pad_634[0x640 - 0x634];
    data::REGISTSTATUS* m_Regist;
    u8 pad_648[0x660 - 0x648];
    // A move in progress (MovePosition, JumpPosition and the like): the position it has
    // reached, where it ends, the frames left and the speeds.
    math::Vec3 m_MovePosition;
    math::Vec3 m_MoveTargetPosition;
    f32 m_MoveFrame;
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    // The move's direction on the XZ plane (degrees) and its length there.
    f32 m_MoveAngle;
    f32 m_MoveDistance;
    u8 pad_698[0x69c - 0x698];
    s32 m_MoveDirection;
    s32 m_FaceDirection;
    // The direction the body is turned, in degrees.
    f32 m_RotDir;
    u8 pad_6a8[0x6d0 - 0x6a8];
    // MOVEMODE_*: what the move in progress is.
    s32 m_MoveMode;
    u8 pad_6d4[0x6e0 - 0x6d4];
    // The sounds of a jump and a landing: null, or the copies in the name buffers.
    const char* m_JumpSound;
    const char* m_LandSound;
    char m_JumpSoundName[0x40];
    char m_LandSoundName[0x40];
    u8 pad_770[0x774 - 0x770];
    // HPGAUGEFLAG_*
    u32 m_HpGaugeFlags;
    // The HP gauge's display timers and their lengths in frames.
    f32 m_HpGaugeTimer;
    s32 m_HpGaugeTime;
    f32 m_HpGaugeDelayTimer;
    s32 m_HpGaugeDelayTime;
    // The HP gauge animation: from and to HP, and the matching rates.
    s32 m_HpGaugeFrom;
    s32 m_HpGaugeTo;
    f32 m_HpGaugeRateTo;
    f32 m_HpGaugeRateFrom;
    // The sound of the unit's talk ("" for none).
    char m_TalkSound[0x40];
    // Values the unit's scripts keep (btl::unit::SetUnitWork and the like).
    UnitWork m_UnitWork[UNIT_WORK_MAX];
    u8 pad_8d8[0x8e0 - 0x8d8];
    math::Vec3 m_UnitWorkVec3[UNIT_WORK_MAX];
    // Handles the unit's scripts keep (btl::unit::SetUnitWorkVoiceHandle and the like).
    snd::VoiceHandle m_UnitWorkVoiceHandle[UNIT_WORK_MAX];
    item::ItemHandle m_UnitWorkItemHandle[UNIT_WORK_MAX];
    effect::EffectHandle m_UnitWorkEffectHandle[UNIT_WORK_MAX];
    u8 pad_ee0[0x1060 - 0xee0];
    // The part the last attack hit.
    UNITPARTS* m_DamageParts;
    u8 pad_1068[0x106c - 0x1068];
    s32 m_HpDamageCount;
    s32 m_TotalHpDamage;
    s32 m_TotalFpDamage;
    u8 pad_1078[0x107c - 0x1078];
    s32 m_HpDamage;
    s32 m_FpDamage;
    s32 m_FpRealDamage;
    u8 pad_1088[0x108c - 0x1088];
    s32 m_DamagePattern;
    u32 m_DamageCode;
    // UNITTOKEN_*
    u32 m_Token;
    u8 pad_1098[0x109c - 0x1098];
    s32 m_SuitoruPoint;
    u8 pad_10a0[0x10a8 - 0x10a0];
    std::string m_AttackWeaponId;
    std::string m_DamageWeaponId;
    s32 m_DamageUnitId;
    u8 pad_10dc[0x1118 - 0x10dc];
    // The script functions run for the unit's events, each with the context running it.
    UnitEvent m_WaitEvent;
    as::ContextHandle m_WaitEventContext;
    as::ContextHandle m_WaitSubEventContext;
    UnitEvent m_UnisonPhaseEvent;
    UnitEvent m_PhaseEvent;
    u8 pad_1238[0x1250 - 0x1238];
    UnitEvent m_AttackEvent;
    as::ContextHandle m_AttackEventContext;
    u8 pad_12b8[0x12d8 - 0x12b8];
    UnitEvent m_ConfusionEvent;
    u8 pad_1328[0x1340 - 0x1328];
    UnitEvent m_DamageEvent;
    as::ContextHandle m_DamageEventContext;
    UnitEvent m_EntryEvent;
    as::ContextHandle m_EntryEventContext;
    UnitEvent m_CeilFallEvent;
    u8 pad_1460[0x1478 - 0x1460];
    UnitEvent m_ActEndEvent;
    u8 pad_14c8[0x14f0 - 0x14c8];
    // The child context RunDataEventChild started.
    as::ContextHandle m_DataEventChildContext;
    s32 m_TalkBodyId;
    u8 pad_150c[0x1510 - 0x150c];
    const char* m_TalkPose;
    char m_TalkPoseName[0x40];
    const char* m_StayPose;
    char m_StayPoseName[0x40];
    u8 pad_15a0[0x15a4 - 0x15a0];
    f32 m_AnimeAutoBlendFrame;
    // The automatic blend in progress, cleared when a part's pose is changed.
    bool m_AnimeAutoBlend;
    u8 pad_15a9[0x15ac - 0x15a9];
    s32 m_AnimeAutoBlendCount;
    u8 pad_15b0[0x1610 - 0x15b0];
    s32 m_BadgeIchikaBachika;
    u8 pad_1614[0x1654 - 0x1614];
    // Nonzero while a badge keeps the unit electrified (CheckStatus counts it as STATUS_BIRIBIRI).
    s32 m_BadgeBiribiri;
    u8 pad_1658[0x165c - 0x1658];
    s32 m_HeartSuitoruPoint;
    s32 m_FlowerSuitoruPoint;
    u8 pad_1664[0x1690 - 0x1664];
    std::string m_PossessionItem;
    u8 pad_16a8[0x16e0 - 0x16a8];
    std::string m_StolenItem;
    u8 pad_16f8[0x1718 - 0x16f8];
    void* m_ItemList;
    s32 m_StolenCoin;
    f32 m_MoveColorLvTarget;
    f32 m_MoveColorLv;
    u8 pad_172c[0x1928 - 0x172c];
    StatusChangeInfo m_StatusChangeInfo[6];
    u8 pad_19e8[0x19f4 - 0x19e8];
    s32 m_AttackCount;
    std::string m_SoundSignalAddName;
    u8 pad_1a10[0x25c8 - 0x1a10];
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
