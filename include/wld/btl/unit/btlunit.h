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
#include "wld/btl/unit/status.h"
#include "wld/res/res.h"
#include "as/manager.h"

namespace wld {
namespace btl {
namespace unit {

// BTLUNIT::m_KindId of the player's units.
const s32 KIND_ID_MARIO = 4;
const s32 KIND_ID_PARTY = 6;

// The slots a unit has for its parts.
const s32 UNIT_PARTS_MAX = 64;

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

// Stops the context `handle` names if it runs, and empties the handle.
inline void StopEvent(as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        as::ContextHandle running(context);
        as::g_Manager->stopContext(running, true);
        handle.m_Index = as::HandlePtr::INVALID_INDEX;
        handle.m_Serial = 0;
        handle.m_Ptr = nullptr;
    }
}

// Starts the function `func` of the script module `script` as the event `event` of the unit
// with index `id` and kind script name `kind`; the context running it (0x7100724990).
as::ContextHandle RunUnitEvent(res::ResHandle& script, const char* kind, u32 id, const char* event,
                               const char* func, s32 arg);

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
        return m_Status.m_SleepTurn == 0 && m_Status.m_StopTurn == 0 && m_Status.m_FreezeTurn == 0 && m_Status.m_KoTurn == 0 &&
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
    bool setStatus(s32 type, s32 turn, s32 power);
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
    // Starts the pose `pose`, or the pose of type `type` from the pose table, on the body
    // (0x710071b3a0, 0x710071b230).
    void changePose(const char* pose);
    void changePoseType(s32 type);
    // Lets the body's sound signals play again, or keeps them from playing (0x710071b540,
    // 0x710071b5b8).
    void enableSoundSignal();
    void disableSoundSignal();
    // Puts the body back in its default pose: the POSETYPE_STAY pose with the idle flag, or the
    // current pose held while a status keeps the unit from moving (0x710071c738).
    void changeDefaultPose();
    // The FP and the maximum FP: Mario's for the partner, who has none of its own
    // (0x710071bef0, 0x710071bf50).
    s32 getFp();
    s32 getMaxFp();
    // Stops every event context of the unit that runs (0x71007200e0).
    void stopAllEvents();
    // Counts the badge `item` among the unit's badges. `flags`: bit 1 set for Mario (his own
    // badges and the item badges), clear for the partner (the _P badges); bit 2 set for a unit
    // that takes no shared badge (0x710071d330).
    void equipItem(u32 flags, std::string item);
    // Counts the unit's badges: bit 0 of `flags` clears the counts first; with bit 1 or 2 the
    // pouch's equipped badges are counted (bit 0 cleared), else the one badge `item`. The system
    // NPC takes none. Then the HP and FP limits are worked out again (0x710071d068).
    void equipItems(u32 flags, const char* item, bool fromPouch);
    // Takes the badge `item` off a unit other than the system NPC; then collects the party-wide
    // badge flags from the pouch's equipped badges and works out the HP and FP limits again
    // (0x710071dd10).
    void unequipItem(u32 flags, const char* item);
    // Works out the maximum HP and FP from the pouch and the badges; bit 0 of `flags` also
    // takes the current values from the pouch (0x710071b718).
    void reviseHpFp(bool fromPouch);
    as::ContextHandle startWaitEvent();
    as::ContextHandle startWaitSubEvent(const char* func);
    // The Koopa shell guarding this unit, or null (0x710071c410).
    BTLUNIT* getGuardKoura();
    void clearAllStatus();          // 0x7100719be0
    // The turns the status display shows for a status, 0 for none (0x710071a670); shows a
    // status, for good (99) or for one turn (0x710071adfc); stops showing one (0x710071af54);
    // true while it shows any (0x710071b104).
    s32 getDispStatus(s32 type);
    void setDispStatus(s32 type, bool keep);
    void clearDispStatus(s32 type);
    bool isDispStatus();
    // True while the unit has the status (a badge's electricity counts as STATUS_BIRIBIRI;
    // 0x710071b0ac).
    bool checkStatus(s32 type);
    // Works out the moves of a unit that has not acted this turn again from its quick and slow
    // statuses (0x710071ad40).
    void resetMoveCount();
    // FAKE: always_inline (setStatus holds two copies and calls resetMoveCount for the others).
    __attribute__((always_inline)) void calcMoveCount();
    // The value of the entry `index` of the unit's data table, 0 for none (0x710071b6ac).
    s64 getData(s32 index);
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
    // The parts by slot; the first is also the head of the list.
    union {
        UNITPARTS* m_Parts;
        UNITPARTS* m_PartsTable[UNIT_PARTS_MAX];
    };
    // The unit's data table (ChangeDataTable), ended by an entry of index 0.
    const data::BATTLEDATA* m_DataTable;
    // UNITFLAG_*
    u32 m_UnitFlags;
    s32 m_MultiItemState;
    s32 m_MaxMoveCount;
    s32 m_MoveCount;
    s32 m_ThisTurnMaxMoveCount;
    // The turns a slowed unit that cannot halve its moves has waited.
    s32 m_SlowWaitTurn;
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
    // The maximum HP and FP without the badges (reviseHpFp).
    s32 m_BaseMaxHp;
    s32 m_Hp;
    s32 m_MaxFp;
    s32 m_BaseMaxFp;
    u8 pad_478[0x47c - 0x478];
    s32 m_Fp;
    u8 pad_480[0x484 - 0x480];
    f32 m_StatusMg;
    f32 m_BaseStatusMg;
    // The statuses the unit has, the ones its status display shows (99 turns or 1 while it
    // shows one) and the ones it had before the last change.
    UnitStatus m_Status;
    UnitStatus m_DispStatus;
    UnitStatus m_PrevStatus;
    // STATUSFLAG_*
    u32 m_StatusFlags;
    // The unit guarding this one.
    s32 m_ProtectId;
    // The turns the partner's skill and item commands stay disabled (DisablePartyCommand).
    s32 m_SkillDisableTurn;
    s32 m_ItemDisableTurn;
    // What the status display shows for STATUS_NO_WAZA (the partner's).
    s32 m_SkillDisableDisp;
    u8 pad_638[0x640 - 0x638];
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
    u8 pad_10dc[0x10e0 - 0x10dc];
    // The script module of the unit's kind, which holds its event functions.
    res::ResHandle m_ScriptRes;
    as::ContextHandle m_InitEventContext;
    // The script functions run for the unit's events, each with the context running it.
    UnitEvent m_WaitEvent;
    as::ContextHandle m_WaitEventContext;
    as::ContextHandle m_WaitSubEventContext;
    UnitEvent m_UnisonPhaseEvent;
    UnitEvent m_PhaseEvent;
    as::ContextHandle m_PhaseEventContext;
    UnitEvent m_AttackEvent;
    as::ContextHandle m_AttackEventContext;
    u8 pad_12b8[0x12c0 - 0x12b8];
    as::ContextHandle m_AttackSubEventContext;
    UnitEvent m_ConfusionEvent;
    as::ContextHandle m_ConfusionEventContext;
    UnitEvent m_DamageEvent;
    as::ContextHandle m_DamageEventContext;
    UnitEvent m_EntryEvent;
    as::ContextHandle m_EntryEventContext;
    UnitEvent m_CeilFallEvent;
    as::ContextHandle m_CeilFallEventContext;
    UnitEvent m_ActEndEvent;
    as::ContextHandle m_ActEndEventContext;
    u8 pad_14e0[0x14f0 - 0x14e0];
    // The child context RunDataEventChild started.
    as::ContextHandle m_DataEventChildContext;
    s32 m_TalkBodyId;
    u8 pad_150c[0x1510 - 0x150c];
    const char* m_TalkPose;
    char m_TalkPoseName[0x40];
    const char* m_StayPose;
    char m_StayPoseName[0x40];
    // Pose changes of the stay pose blend automatically.
    bool m_AnimeAutoBlendEnabled;
    u8 pad_15a1[0x15a4 - 0x15a1];
    f32 m_AnimeAutoBlendFrame;
    // The automatic blend in progress, cleared when a part's pose is changed.
    bool m_AnimeAutoBlend;
    u8 pad_15a9[0x15ac - 0x15a9];
    s32 m_AnimeAutoBlendCount;
    u8 pad_15b0[0x15f8 - 0x15b0];
    // How many of each badge the unit wears (equipItem), named after the items: ITEM_BADGE_<name>
    // and, for the partner, ITEM_BADGE_<name>_P.
    s32 m_BadgePinchDeLucky;
    s32 m_BadgeTamaNiLucky;
    s32 m_BadgeKekkouLucky;
    u8 pad_1604[0x1608 - 0x1604];
    s32 m_BadgePowerPlus;
    s32 m_BadgeMorohaNoYaiba;
    s32 m_BadgeIchikaBachika;
    s32 m_BadgeKikenDePower;
    s32 m_BadgePinchDeGanbaru;
    s32 m_BadgeNamakuraYaiba;
    s32 m_Badge2baiDamage;
    s32 m_BadgePinchDeMamoru;
    s32 m_BadgeBougyoPlus;
    s32 m_BadgeNiceDeBougyo;
    s32 m_BadgeHappyHeart;
    s32 m_BadgeHappyFlower;
    s32 m_BadgeDamageGaeshi;
    s32 m_BadgeHeartFueru;
    s32 m_BadgeFlowerFueru;
    // Two ITEM_BADGE_2KAI_ITEM count as one ITEM_BADGE_3KAI_ITEM.
    u32 m_Badge2kaiItem;
    u32 m_Badge3kaiItem;
    s32 m_BadgeFlowerSetuyaku;
    s32 m_BadgeItumoGenki;
    // Nonzero while a badge keeps the unit electrified (CheckStatus counts it as STATUS_BIRIBIRI).
    s32 m_BadgeBiribiri;
    s32 m_BadgeDamageFlower;
    s32 m_HeartSuitoruPoint;
    s32 m_FlowerSuitoruPoint;
    s32 m_BadgeCoinModoru;
    s32 m_BadgeCharge;
    s32 m_BadgeSuperCharge;
    s32 m_BadgeJumpOnly;
    s32 m_BadgeHammerOnly;
    s32 m_BadgeIcenoChikara;
    s32 m_BadgeTogeWoGuard;
    s32 m_BadgeSuperAppeal;
    s32 m_BadgeNanikaLucky;
    s32 m_BadgeAcEasy;
    s32 m_BadgeAcDifficult;
    std::string m_PossessionItem;
    u8 pad_16a8[0x16c8 - 0x16a8];
    std::string m_HeldItem;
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

// Starts the pose `pose` on a part: the anime flags `flags` (bits 0 and 1 and the variant's), the
// blend `blend`, and (unless `keepMotion`) the motion from its start at normal speed.
inline void ChangePose(UNITPARTS* p, const char* pose, f32 blend, u32 flags, bool keepMotion) {
    strcpy(p->m_PoseName, pose);
    p->m_Unit->m_AnimeAutoBlend = false;
    p->m_Unit->m_AnimeAutoBlendCount = 0;
    p->m_PoseBlend = blend;
    p->m_PoseSpeedRate = 1.0f;
    p->m_PoseFrameRate = 1.0f;
    if (!keepMotion) {
        p->m_MotionSpeed = 1.0f;
        p->m_MotionFrame = 0.0f;
    }
    p->m_AnimeFlags = (p->m_AnimeFlags & ~0x69b) | flags;
}

// ChangePose for a pose that may be a damage pose (`damage`), which also sets bit 3 of the anime
// flags.
inline void ChangePose(UNITPARTS* p, const char* pose, f32 blend, u32 flags, bool keepMotion, bool damage) {
    strcpy(p->m_PoseName, pose);
    p->m_Unit->m_AnimeAutoBlend = false;
    p->m_Unit->m_AnimeAutoBlendCount = 0;
    p->m_PoseBlend = blend;
    p->m_PoseSpeedRate = 1.0f;
    if (!keepMotion) {
        p->m_MotionSpeed = 1.0f;
        p->m_MotionFrame = 0.0f;
    }
    p->m_AnimeFlags = (p->m_AnimeFlags & ~0x69b) | (damage ? flags | 8 : flags);
    p->m_PoseFrameRate = 1.0f;
}

// True for the types of the damage poses.
inline bool IsDamagePose(s32 type) { return type >= POSETYPE_DMG_START && type <= POSETYPE_DMG_DEFAULT; }

// Puts the talking part of the unit with index `id` in the unit's stay pose, if it has one
// (0x710071b46c).
void ChangeStayPose(u32 id);

// The pose of type `type` in the part's table, or else its fallback: the normal status pose for
// a status, POSETYPE_DMG_DEFAULT for a damage pose, POSETYPE_DEFAULT for the others.
inline const char* FindPose(UNITPARTS* p, s32 type) {
    s32 fallback;
    if (type < POSETYPE_DMG_START) {
        fallback = STATUS_NORMAL;
    } else if (type <= POSETYPE_DMG_DEFAULT) {
        fallback = POSETYPE_DMG_DEFAULT;
    } else if (type <= POSETYPE_DEFAULT) {
        fallback = POSETYPE_DEFAULT;
    } else {
        return nullptr;
    }
    const data::BATTLEPOSE* entry = p->m_PoseTable;
    if (entry == nullptr) {
        return nullptr;
    }
    for (; entry->m_Type <= POSETYPE_DEFAULT; entry++) {
        if (entry->m_Type == type || entry->m_Type == fallback) {
            return entry->m_Pose;
        }
    }
    return nullptr;
}

// FindPose with the walk of the table written as BTLUNIT's and UNITPARTS's members and the
// pose type natives have it (the table is read first).
inline const char* FindPoseEntry(UNITPARTS* p, s32 type) {
    const data::BATTLEPOSE* entry = p->m_PoseTable;
    s32 fallback;
    if (type < POSETYPE_DMG_START) {
        fallback = STATUS_NORMAL;
    } else if (type <= POSETYPE_DMG_DEFAULT) {
        fallback = POSETYPE_DMG_DEFAULT;
    } else if (type <= POSETYPE_DEFAULT) {
        fallback = POSETYPE_DEFAULT;
    } else {
        return nullptr;
    }
    if (entry == nullptr) {
        return nullptr;
    }
    for (;;) {
        if (entry->m_Type > POSETYPE_DEFAULT) {
            return nullptr;
        }
        if (entry->m_Type == type || entry->m_Type == fallback) {
            return entry->m_Pose;
        }
        entry++;
    }
}

// FindPose without the checks: the type is known to be in range and the table to hold it or
// its fallback.
inline const char* FindPoseUnchecked(UNITPARTS* p, s32 type) {
    const data::BATTLEPOSE* entry = p->m_PoseTable;
    s32 fallback = type <= STATUS_NORMAL ? STATUS_NORMAL : (type <= POSETYPE_DMG_DEFAULT ? POSETYPE_DMG_DEFAULT : POSETYPE_DEFAULT);
    while (entry->m_Type != type && entry->m_Type != fallback) {
        entry++;
    }
    return entry->m_Pose;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
