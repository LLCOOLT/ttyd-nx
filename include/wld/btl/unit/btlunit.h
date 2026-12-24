#pragma once

// A battle unit (RTTI wld::btl::unit::BTLUNIT, derived from wld::HandlePtr): Mario, his partner,
// each enemy and the system units. The battle keeps them in BattleWork::m_Units, indexed by m_Id.
// Members are named after the btl::unit script functions that read and write them.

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
#include "eft/handle.h"
#include "as/manager.h"

namespace wld {
namespace btl {
namespace unit {

// The slots a unit has for its parts.
const s32 UNIT_PARTS_MAX = 64;

// A position component that the position setters leave as it is (the scripts' "no value").
const f32 POSITION_KEEP = -2.5e8f;

// What BTLUNIT::equipItems, equipItem and unequipItem do (their `flags`). Names invented.
const s32 EQUIP_CLEAR = 1 << 0;  // forget the badges counted so far
const s32 EQUIP_MARIO = 1 << 1;  // Mario: not the partner's badges (ITEM_BADGE_<name>_P)
const s32 EQUIP_PARTY = 1 << 2;  // the partner: not Mario's badges

// BTLUNIT::m_HpGaugeMode: which end of the gauge moves while m_HpGaugeTimer runs. Names invented; nothing sets the
// second.
const s32 HPGAUGE_MODE_TO = 0;    // m_HpGaugeRateTo
const s32 HPGAUGE_MODE_FROM = 1;  // m_HpGaugeRateFrom, the rate the enemies' gauges show then (ui::UIEnemyHP::draw)

// The status changes a unit can announce at once.
const s32 STATUS_CHANGE_INFO_MAX = 6;

/** Sets the components of `pos` other than POSITION_KEEP. */
inline void SetPositionKeep(math::Vec3& pos, f32 x, f32 y, f32 z) {
    if (x != POSITION_KEEP) {
        pos.set_x(x);
    }
    if (y != POSITION_KEEP) {
        pos.set_y(y);
    }
    if (z != POSITION_KEEP) {
        pos.set_z(z);
    }
}

/**
 * The display offset of `unit` into those of `x`, `y`, `z` that are not POSITION_KEEP (so they have
 * to hold a value before); all 0 without a unit.
 */
void LoadDispOffset(const BTLUNIT* unit, f32* x, f32* y, f32* z);

/**
 * Puts the unit `entry` describes into the battle: makes it from its data, with its parts, models, badges and
 * script, and starts its first event; null when the battle is full.
 */
BTLUNIT* BattleUnitEntry(data::ENTRYUNIT* entry);

}  // namespace unit

// Indices of the units' data tables the constants registered with the scripts (BATTLEDATAINDEX_*,
// wld/btl/constants.h) leave out. Names invented after the events the tables hold there.
const s32 BATTLEDATAINDEX_EVT_REACTION = 62;
const s32 BATTLEDATAINDEX_EVT_PARTY_REBORN = 68;
const s32 BATTLEDATAINDEX_EVT_PRE_ENTRY = 73;
const s32 BATTLEDATAINDEX_EVT_FIRST_ATTACK_ENTRY = 74;

namespace data {

/**
 * One entry of a unit's data table: what the scripts get for index `m_Index` (the event to run,
 * or a value).
 */
struct BATTLEDATA {
    s32 m_Index;
    unit::UnitWork m_Data;
};

// The data tables by name; see unit_data.h.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEDATA> g_BattleDataTable;
/** Adds a data table unless one has the name already. */
void AddBattleData(const char* name, BATTLEDATA* data);

}  // namespace data

namespace ui {
struct StatusIconWork;
}  // namespace ui

namespace unit {

/**
 * A script function the unit runs for an event (BTLUNIT::m_WaitEvent and the like): its name,
 * copied, and the value naming it (a UNITWORK_STRING pointing at the name, or UNITWORK_INT 0
 * for none).
 */
struct UnitEvent {
    char m_Name[0x40];
    UnitWork m_Func;

    /** Sets the event to the script function `func`. */
    void set(const as::string& func) {
        strcpy(m_Name, func.c_str());
        m_Func.m_Value.str = m_Name;
        m_Func.m_Type = UNITWORK_STRING;
    }
};

/** Stops the context `handle` names if it runs, and empties the handle. */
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

/**
 * Starts the function `func` of the script module `script` as the event `event` of the unit with index `id`
 * and kind script name `kind`; the context running it.
 */
as::ContextHandle RunUnitEvent(res::ResHandle& script, const char* kind, u32 id, const char* event,
                               const char* func, s32 arg);
/**
 * Starts `func` as the sub-event `sub` of a unit's event (context "<kind>_<id>_<sub>_<event>"): from the sub
 * script (LoadSubScript) when that has the function, else from `script`.
 */
as::ContextHandle RunUnitEvent(res::ResHandle& script, const char* kind, u32 id, u32 sub,
                               const char* event, const char* func, s32 arg);
/** Starts `func` as a unit's event without naming a script module: the function is looked up in every script. */
as::ContextHandle RunUnitEvent(const char* kind, u32 id, const char* event, const char* func, s32 arg);
/** Starts `func` as the event "none" of `name` with index `id`, or index 0, with no script module. */
as::ContextHandle RunEvent(const char* name, u32 id, const char* func, s32 arg);
as::ContextHandle RunEvent(const char* name, const char* func, s32 arg);
/** Stops the context `handle` names, running or not. */
void KillEvent(const as::ContextHandle& handle);
/**
 * Loads the script module "contents:/script/wld/btl/unit/<dir>/<name>.bin" of another unit kind in place of
 * the last one: the sub script, whose events GetAndRunConfuseActEvent and the battle's act sequence borrow,
 * and the item script EnemyItemUse runs. Release* /Stop* release the module or stop its contexts.
 */
void LoadSubScript(const char* dir, const char* name);
void ReleaseSubScript();
void StopSubScript();
void LoadItemScript(const char* dir, const char* name);
void StopItemScript();
/** Whether the script module of `script` has the function `func`. */
bool HasEventFunction(res::ResHandle& script, const char* func);
/** `item` when an enemy holding it can use it (a badge, or one of the items enemies use), else "ITEM_NULL". */
const char* GetUsableItem(const char* item);
class BTLUNIT;
/**
 * Removes the unit from the battle: stops its events (and with `stopScript` its script's contexts), keeps a
 * stolen item of a party member in the battle setup, frees its parts and its models and gives it back to the
 * unit pool; false when it is not a unit of the battle.
 */
bool BattleUnitDelete(BTLUNIT* unit, bool stopScript);
// The sub script and the item script.
extern __attribute__((visibility("hidden"))) res::ResHandle g_SubScript;
extern __attribute__((visibility("hidden"))) res::ResHandle g_ItemScript;

// The bit of a damage code that marks a damage event run directly (RunHitEventDirect).
const u32 DAMAGE_EVENT_DIRECT = 0x100;

/** True while the context `handle` names runs (the event scripts of a unit). */
inline bool IsEventRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        u32 index = context->m_HandleIndex;
        return index != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[index].ptr == context;
    }
    return false;
}

/** BTLUNIT::m_MoveMode: the move in progress. */
enum MoveMode {
    MOVEMODE_NONE = 0,
    MOVEMODE_MOVE = 1,  // MovePosition
    // Mario's JumpPosition: the step onto an enemy, then the bounce off it.
    MOVEMODE_STEP = 2,
    MOVEMODE_BOUNCE = 3,
};

/**
 * An entry of BTLUNIT::m_ItemList: an item name and its weight (the list ends with "ITEM_NULL"
 * and a weight of 0 or less).
 */
struct UnitItemEntry {
    const char* m_Item;
    s32 m_Rate;
};

/** A status change the unit announces (BTLUNIT::m_StatusChangeInfo). */
struct StatusChangeInfo {
    s32 m_Status;  // -1: none
    s32 m_Strength;
    // The stagger and the stacking offset BattleStatusChangeInfoSetAnnouce gives each entry.
    s32 m_Stagger;
    s32 m_StackOffset;
    s32 reserved_10[2];
    s32 m_Changed;
    // BTLUNIT::m_StatusChangeSerial when the entry was set: the messages show oldest first.
    s32 m_Serial;
};

/** A unit of the battle: Mario, a partner, an enemy or an object that can be hit. */
class BTLUNIT : public HandlePtr {
public:
    // FAKE: out of line in btlunit.cpp with the destructor and BattleUnitEntry (which inlines it): an inline
    // constructor in the header would cost the vtable its direct access there.
    BTLUNIT();
    virtual ~BTLUNIT();

    /**
     * The part with id `id`: the first part when `id` is negative or the unit has one part,
     * null when no part has that id.
     */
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

    /**
     * The body: the first part with PARTSATTR_Body (the first part when there is none). A unit
     * always has a part, and the body's id is in the list.
     */
    // FAKE: always_inline, so that it is inlined at every use, as in the original.
    __attribute__((always_inline)) UNITPARTS* getBodyParts() {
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

    /**
     * The body (as getBodyParts), or null when no part has the body's id or the unit has no
     * part.
     */
    // FAKE: always_inline, so that it is inlined at every use, as in the original.
    __attribute__((always_inline)) UNITPARTS* findBodyParts() {
        s32 id = -1;
        for (UNITPARTS* parts = m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & PARTSATTR_Body) {
                id = parts->getId();
                break;
            }
        }
        return getParts(id);
    }

    /**
     * True while the unit is hidden, or is Vivian keeping the party in the shadows (her unit
     * work 4 counts the turns).
     */
    bool isShadowGuard() const {
        if (m_Attribute & UNITATTR_Hide) {
            return true;
        }
        if (m_Kind == "UNITKIND_PARTY_VIVIAN" && m_UnitWork[4].getInt() > 0) {
            return true;
        }
        return false;
    }

    /** True unless a status keeps the unit from acting this turn. */
    bool canAct() const {
        return m_Status.m_SleepTurn == 0 && m_Status.m_StopTurn == 0 && m_Status.m_FreezeTurn == 0 && m_Status.m_KoTurn == 0 &&
               !(m_StatusFlags & STATUSFLAG_TURN);
    }

    /**
     * Adds `hp` up to the maximum and shows the gain on the HP gauge (an HPInfinity unit's gauge
     * does not move).
     */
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
        m_HpGaugeTimer = time;
        m_HpGaugeDelayTimer = delay;
        m_HpGaugeFlags |= HPGAUGEFLAG_LAST_ATTACK;
    }

    /** Sets the HP, and starts the HP gauge there. */
    void setHp(s16 hp) {
        m_Hp = hp;
        m_HpGaugeFrom = hp;
        m_HpGaugeTo = hp;
        f32 rate = static_cast<f32>(hp) / m_MaxHp;
        m_HpGaugeRateFrom = rate;
        m_HpGaugeRateTo = rate;
    }

    /** Sets the rotation, each angle brought into [0, 360). */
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

    /** Gives the unit a status for `turn` turns at `power`; a zero turn count clears it. */
    bool setStatus(s32 type, s32 turn, s32 power);
    /** The turns and power left of a status. */
    void getStatus(s32 type, s32* turn, s32* power);
    /** Sets or clears STATUSFLAG_PINCH and STATUSFLAG_DANGER by the unit's HP. */
    void checkPinchStatus(bool first);
    /** The turns and power left of status `type` before the last one was given. */
    void getPrevStatus(s32 type, s32* turn, s32* power);
    /**
     * The sound to play when the unit lands, for the ground it stands on ("" for none). The name is built in a
     * static buffer.
     */
    const char* getLandSound();
    /** The talk sound and the death sound of the unit's kind, "" for none. */
    const char* getTalkSound() const;
    const char* getDeadSound() const;
    /** Starts the pose `pose`, or the pose of type `type` (POSETYPE_*) from the pose table, on the body. */
    void changePose(const char* pose);
    void changePoseType(s32 type);
    /** Lets the body's sound signals play again, or keeps them from playing. */
    void enableSoundSignal();
    void disableSoundSignal();
    /**
     * Puts the body in its pose for the command menu (POSETYPE_COMMAND). A unit in danger or with a status that shows
     * in its pose gets the pose of that instead.
     */
    void changeDefaultPose();
    /** The FP and the maximum FP: Mario's for the partner, who has none of its own. */
    s32 getFp();
    s32 getMaxFp();
    /** Stops every event context of the unit that runs. */
    void stopAllEvents();
    /** Counts the badge `item` among the unit's badges, if it is one for the unit (EQUIP_MARIO, EQUIP_PARTY). */
    void equipItem(u32 flags, std::string item);
    /**
     * Counts the unit's badges: for Mario and the partner (EQUIP_*) those worn in the pouch, else the one badge `item`.
     * The system NPC takes none. Then the HP and FP limits are worked out again (reviseHpFp).
     */
    void equipItems(u32 flags, const char* item, bool fromPouch);
    /**
     * Takes the badge `item` off a unit other than the system NPC; then collects the party-wide badge flags
     * from the pouch's equipped badges and works out the HP and FP limits again.
     */
    void unequipItem(u32 flags, const char* item);
    /**
     * Works out the maximum HP and FP from the pouch and the badges; with `fromPouch` also the partner's HP from the
     * pouch.
     */
    void reviseHpFp(bool fromPouch);
    /**
     * Stops the wait event and starts it again from m_WaitEvent, or starts the function `func` beside it; the context
     * running it.
     */
    as::ContextHandle startWaitEvent();
    as::ContextHandle startWaitSubEvent(const char* func);
    /** The Koopa shell guarding this unit, or null. */
    BTLUNIT* getGuardKoura();
    void clearAllStatus();
    /**
     * The turns the status display shows for a status, 0 for none; shows a status, for good (99) or for one
     * turn; stops showing one; true while it shows any.
     */
    s32 getDispStatus(s32 type);
    void setDispStatus(s32 type, bool keep);
    void clearDispStatus(s32 type);
    bool isDispStatus();
    /** True while the unit has the status (a badge's electricity counts as STATUS_BIRIBIRI). */
    bool checkStatus(s32 type);
    /** Works out again how many acts a unit that has not acted this turn has, by STATUS_QUICK and STATUS_SLOW. */
    void resetMoveCount();
    // FAKE: always_inline: the original inlines it twice in setStatus and calls resetMoveCount at the other places.
    __attribute__((always_inline)) void calcMoveCount();
    /** The value of the entry `index` of the unit's data table, 0 for none. */
    s64 getData(s32 index);
    void phaseEventStartDeclare();
    /** Stops the unit's other events and runs `func` as its "damage" event for the damage code `code`. */
    as::ContextHandle runDamageEvent(s32 code, const UnitWork& func);
    /**
     * The FP `weapon` takes from the unit, after its badges, and paying them and the weapon's star power (the
     * GameCube release's BtlUnit_PayWeaponCost).
     */
    s32 getWeaponCost(data::WEAPON* weapon);
    void payWeaponCost(data::WEAPON* weapon);
    /** Plays the sound `name` at the unit. */
    snd::VoiceHandle playSePos(const char* name, f32 delay, f32 volume, f32 pitch);
    /** Plays the sound `name` from the body. */
    snd::VoiceHandle playSe(const char* name, f32 delay, f32 volume, f32 pitch);
    /**
     * Where `parts` is hit: its position plus its hit offsets, scaled by the unit's size and mirrored by its
     * side's facing.
     */
    math::Vec3 getHitPos(UNITPARTS* parts);
    /** Writes where `parts` is hit to `out`. */
    void getHitPos(UNITPARTS* parts, math::Vec3* out);
    /** Mario's or the partner's HP, FP and limits from the pouch, and back to it. */
    void setParamFromPouch();
    void setParamToPouch();
    /** One frame of the unit's HP gauge. */
    void hpGaugeMain();
    /**
     * Starts the damage event m_DamageEvent for the damage code `code` (none when it has no function), and the
     * phase event, m_UnisonPhaseEvent when `unison`, else m_PhaseEvent; the context running it.
     */
    as::ContextHandle startDamageEvent(s32 code);
    as::ContextHandle startPhaseEvent(bool unison);
    /** Shows the unit for a frame: its parts' poses, colours and places, and its item (GameCube TTYD's btlDispMain). */
    void disp();

    // Its index in BattleWork::m_Units.
    s32 m_Id;
    u8 pad_14[0x18 - 0x14];
    std::string m_KindBase;
    // The kind id of its unit data (UNITDATA::m_KindId, UNITKIND_*; an enemy can be tattled).
    s32 m_DataKindId;  // 0x30
    u8 pad_34[0x38 - 0x34];
    std::string m_KindMonosiri;
    // A UNITKIND_* name.
    std::string m_Kind;
    // UNITKIND_*
    s32 m_KindId;
    // BTL_BELONG_*
    s32 m_Belong;
    s32 m_Rank;
    s32 m_PartyNumber;
    const data::UNITFIXDATA* m_FixData;  // 0x78
    data::UNITDATA* m_UnitData;
    // The parts by slot; the first is also the head of the list that UNITPARTS::m_Next goes on.
    union {
        UNITPARTS* m_Parts;
        UNITPARTS* m_PartsTable[UNIT_PARTS_MAX];
    };
    // The unit's data table (ChangeDataTable), ended by an entry of index 0.
    const data::BATTLEDATA* m_DataTable;
    // UNITFLAG_*
    u32 m_UnitFlags;
    // UNIT_MOVE_STATE_* (wld/btl/seq_command.h)
    s32 m_MultiItemState;
    s32 m_MaxMoveCount;
    s32 m_MoveCount;
    s32 m_ThisTurnMaxMoveCount;
    // The turns a slowed unit that cannot halve its moves has waited.
    s32 m_SlowWaitTurn;
    s32 m_SwallowParam;
    // SWALLOWATTR_*
    s32 m_SwallowAttribute;
    // The order the units act in a phase, the higher first (CommandWork::sortPhaseMoveTable).
    s32 m_MovePriority;  // 0x2b0
    // The phase the unit moves in (BTLSEQ_PHASE_*; CommandWork::seqAct tests the player's).
    s32 m_MovePhase;  // 0x2b4
    u8 pad_2b8[0x2c0 - 0x2b8];
    math::Vec3 m_HomePosition;
    math::Vec3 m_Position;
    math::Vec3 reserved_2e0;  // the entry position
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
    s32 m_TurnStartHp;  // 0x478: m_Hp at the start of the turn (CommandWork::startTurn)
    s32 m_Fp;
    s32 m_TurnStartFp;  // 0x480: m_Fp at the start of the turn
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
    u8 pad_648[0x650 - 0x648];
    // Where an elliptic move started (btl::unit::EllipseMovePosition).
    union {
        UnitMove m_Move;  // 0x650
        struct {
            math::Vec3 m_MoveStartPosition;  // 0x650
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
            // The height of an arched jump (btl::unit::mario::JumpPosition), or the frames an elliptical move has run
            // (btl::unit::EllipseMovePosition).
            union {
                f32 m_JumpHeight;  // 0x698
                f32 m_MoveElapsed;
                // The frames of the whole move (party::YoshiYoroyoroJumpCalcParam).
                f32 m_MoveTotalFrame;
            };
            s32 m_MoveDirection;
            s32 m_FaceDirection;
            // The direction the body is turned, in degrees.
            f32 m_RotDir;
            u8 pad_6a8[0x6b0 - 0x6a8];
            // An arched jump (btl::unit::mario::JumpPosition): the step along the line each frame, the
            // angle of the arch's second wave (degrees) and its step, and the height reached.
            math::Vec3 m_JumpStep;   // 0x6b0
            f32 m_JumpAngle;         // 0x6c0
            f32 m_JumpAngleSpeed;    // 0x6c4
            f32 m_JumpY;             // 0x6c8
            u8 pad_6cc[0x6d0 - 0x6cc];
            // MOVEMODE_*: what the move in progress is.
            s32 m_MoveMode;
            u8 pad_6d4[0x6e0 - 0x6d4];
        };
    };
    // The sounds of a jump and a landing: null, or the copies in the name buffers.
    const char* m_JumpSound;
    const char* m_LandSound;
    char m_JumpSoundName[0x40];
    char m_LandSoundName[0x40];
    // HPGAUGE_MODE_*
    s32 m_HpGaugeMode;  // 0x770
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
    eft::Handle m_UnitWorkEftHandle[UNIT_WORK_MAX];
    // The part the last attack hit.
    UNITPARTS* m_DamageParts;
    s32 reserved_1068;  // 0x1068
    s32 m_HpDamageCount;
    s32 m_TotalHpDamage;
    s32 m_TotalFpDamage;
    s32 m_TotalFpRealDamage;  // 0x1078: m_FpRealDamage of each hit added up
    s32 m_HpDamage;
    s32 m_FpDamage;
    s32 m_FpRealDamage;
    // Set to attacker->m_AttackHitCount when hit or superguarded (BattleCheckDamage, BattleCalculateDamage).
    s32 m_LastAttackHitCount;  // 0x1088
    s32 m_DamagePattern;
    u32 m_DamageCode;
    // UNITTOKEN_*
    u32 m_Token;
    s32 m_AttackHitCount;  // 0x1098: incremented per hit in BattleCheckDamage
    s32 m_SuitoruPoint;
    // How many times a unit of the other side attacked this one this turn.
    s32 m_TurnAttackedCount;  // 0x10a0
    u8 pad_10a4[0x10a8 - 0x10a4];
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
    // How CommandWork::seqAct runs the attack event: bit 0 keeps the status window, bit 2 lets Mario's shell go on
    // following the unit (BTLUNIT::disp), bits 1 and 4 skip the confusion and electric checks (1 for a unit that
    // cannot be commanded, 3 and 0x13 for the data events of a flip and of Vivian's veil).
    u32 m_AttackEventMode;  // 0x12b8
    u8 pad_12bc[0x12c0 - 0x12bc];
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
    // The event function, by address, the unit runs instead of taking the damage when its attack is
    // superguarded; 0 for none. Cleared when its act starts. Unknown: nothing sets it.
    s64 m_CounteredEvent;  // 0x14e0
    // The serial number of the last data event (RunDataEvent and RunDataEventChild start them
    // from 100), which keeps their context names apart.
    s32 m_DataEventSerial;  // 0x14e8
    u8 pad_14ec[0x14f0 - 0x14ec];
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
    // The is_first argument of msg::pm2's PrintBattleAutoBlend.
    bool m_AnimeAutoBlendFirst;
    u8 pad_15a2[0x15a4 - 0x15a2];
    f32 m_AnimeAutoBlendFrame;
    // The automatic blend in progress, cleared when a part's pose is changed.
    bool m_AnimeAutoBlend;
    u8 pad_15a9[0x15ac - 0x15a9];
    s32 m_AnimeAutoBlendCount;
    // The pose the battle messages put back on the talking part while the blend runs.
    const char* m_AnimeAutoBlendPose;
    // The copy m_AnimeAutoBlendPose points at (UNITPARTS::changeTalkPose).
    char m_AnimeAutoBlendPoseName[0x40];  // 0x15b8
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
    s32 m_BadgeFlowerSetuyaku;  // Flower Saver: lowers the FP cost of moves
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
    // The item shown over the unit (UnitItemDisp; made by the item manager the first time).
    item::ItemHandle m_PossessionItemIcon;  // 0x16a8
    std::string m_HeldItem;
    std::string m_StolenItem;
    item::ItemHandle m_StolenItemIcon;  // 0x16f8
    // The items the unit may hold, with their weights (PickupItem), ended by ITEM_NULL.
    const UnitItemEntry* m_ItemList;
    s32 m_StolenCoin;
    f32 m_MoveColorLvTarget;
    f32 m_MoveColorLv;
    u8 pad_172c[0x1730 - 0x172c];
    // Data a unit kind keeps for itself (the GameCube release's countersetWeapon; the fake Mario:
    // his enemy::FakerParam table, one per gullible partner).
    void* m_KindWork;  // 0x1730
    // Frees m_KindWork when the unit is deleted (null: it is given back to g_BattleAllocator).
    void (*m_KindWorkFree)(BTLUNIT* unit);  // 0x1738
    effect::EffectHandle reserved_1740;      // 0x1740
    // The effects of the unit's statuses (BattleStatusEffectMain): the sleep Zs, the burn
    // flames, the ice block (shown once m_FreezeDelay has run out; m_FreezeBreak once it is
    // up, so that it breaks when the freeze ends), the sparks and the shadow.
    effect::EffectHandle m_SleepEffect;  // 0x1760
    effect::EffectHandle m_FireEffect;   // 0x1780
    effect::EffectHandle m_FreezeEffect;  // 0x17a0
    bool m_FreezeStarted;  // 0x17c0
    u8 pad_17c1[0x17c4 - 0x17c1];
    f32 m_FreezeDelay;  // 0x17c4
    bool m_FreezeBreak;  // 0x17c8
    u8 pad_17c9[0x17d0 - 0x17c9];
    effect::EffectHandle m_BiribiriEffect;  // 0x17d0
    effect::EffectHandle m_HideEffect;      // 0x17f0
    // The burn damage at the start of a turn (BSE_TurnFirstProcessEffectMain): its step, whether
    // it runs, its time, the flame's scale, the flame and its sound and vibration.
    s32 m_BurnDamageFlameState;   // 0x1810
    s32 m_BurnDamageFlameActive;  // 0x1814
    f32 m_BurnDamageFlameTime;    // 0x1818
    f32 m_BurnDamageFlameScale;   // 0x181c
    effect::EffectHandle m_BurnDamageFlameEffect;  // 0x1820
    snd::VoiceHandle m_BurnDamageSound;  // 0x1840
    snd::VoiceHandle m_BurnDamageVib;    // 0x1850
    // The smoke of a size change back to normal, and whether the unit was big or small.
    effect::EffectHandle m_BigSmokeEffect;  // 0x1860
    bool m_Big;  // 0x1880
    u8 pad_1881[0x1888 - 0x1881];
    effect::EffectHandle m_SmallSmokeEffect;  // 0x1888
    bool m_Small;  // 0x18a8
    u8 pad_18a9[0x18b0 - 0x18a9];
    effect::EffectHandle reserved_18b0;  // 0x18b0
    // The effects of STATUS_TUYOTUYO and STATUS_YOWAYOWA (started elsewhere) and the time they
    // have been placed for.
    effect::EffectHandle m_TuyotuyoEffect;  // 0x18d0
    f32 m_TuyotuyoEffectTime;  // 0x18f0
    u8 pad_18f4[0x18f8 - 0x18f4];
    effect::EffectHandle m_YowayowaEffect;  // 0x18f8
    f32 m_YowayowaEffectTime;  // 0x1918
    u8 pad_191c[0x1920 - 0x191c];
    // The status icons' work (ui::UIStatusIcon::updateIcons), from g_BattleAllocator and freed when
    // the unit is deleted.
    ui::StatusIconWork* m_StatusIconWork;  // 0x1920
    StatusChangeInfo m_StatusChangeInfo[STATUS_CHANGE_INFO_MAX];
    // Counts the status changes the unit has queued (StatusChangeInfo::m_Serial).
    s32 m_StatusChangeSerial;  // 0x19e8
    u8 pad_19ec[0x19f0 - 0x19ec];
    s32 reserved_19f0;
    s32 m_AttackCount;
    std::string m_SoundSignalAddName;

    void clear();
};
static_assert(sizeof(BTLUNIT) == 0x1a10, "BTLUNIT layout");

/**
 * Starts the pose `pose` on a part: the anime flags `flags` (ANIME_FLAGS_SET_POSE and others), the
 * blend `blend`, and (unless `keepMotion`) the motion from its start at normal speed.
 */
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
    p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_POSE_MASK) | flags;
}

/** ChangePose for a pose that may be a damage pose (`damage`: disp::BTL_ANMFLG_DAMAGE is set too). */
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
    p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_POSE_MASK) | (damage ? flags | disp::BTL_ANMFLG_DAMAGE : flags);
    p->m_PoseFrameRate = 1.0f;
}

/** True for the types of the damage poses. */
inline bool IsDamagePose(s32 type) {
    return type >= POSETYPE_DMG_START && type <= POSETYPE_DMG_DEFAULT;
}

/** Puts the talking part of the unit with index `id` in the unit's stay pose, if it has one. */
void ChangeStayPose(u32 id);

/**
 * The pose of type `type` in the part's table, or else its fallback: the normal status pose for
 * a status, POSETYPE_DMG_DEFAULT for a damage pose, POSETYPE_DEFAULT for the others.
 */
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

/** The pose for situation `type` in a pose table, as FindPose; the members of BTLUNIT and UNITPARTS use this one. */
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
        if (entry->m_Type == type) {
            return entry->m_Pose;
        }
        if (entry->m_Type == fallback) {
            return entry->m_Pose;
        }
        entry++;
    }
}

/**
 * FindPose without the checks: the type is known to be in range and the table to hold it or
 * its fallback.
 */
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
