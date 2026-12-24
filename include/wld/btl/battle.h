#pragma once

// The battle in progress: the work object the battle code keeps behind wld::btl::g_BattleWork
// (no RTTI), with the table of battle units, and the lookup every btl native starts with.

#include <stddef.h>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "snd/handle_ptr.h"
#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/fld/handles.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/audience.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace chr {
class Manager;
}  // namespace chr
namespace btl {

// Handles to the battle's objects (RTTI names).
namespace effect {
class EffectHandle;
class Manager;
// effect.h's name for the manager.
typedef Manager EffectManager;
}  // namespace effect
namespace item {
class ItemHandle;
}  // namespace item
namespace map {
class Manager;
}  // namespace map
namespace mobj {
class MobjHandle;
}  // namespace mobj
namespace ui {
class Manager;
}  // namespace ui
namespace unit {
class ModelManager;
}  // namespace unit

const s32 UNIT_MAX = 64;

// The BattleWork::m_BattleFlags bit that IsACMasterMode tests: the scripts' BATTLEFLAG_BADGE_SWITCH.
const u32 BATTLE_FLAG_AC_MASTER = BATTLEFLAG_BADGE_SWITCH;
// The BattleWork::m_BattleFlags bit of a battle that ends as the countdown runs out (BTLSEQ_END_TIME_UP; no
// script constant): the pads are shut out and EnableBattleNoInterrupt waits.
const u32 BATTLE_FLAG_TIME_UP = 0x2000000;
// The BattleWork::m_BattleFlags bit RestartEnemySelect sets: the command input starts at the choice of the
// target (no script constant).
const u32 BATTLE_FLAG_RESTART_TARGET_SELECT = 0x1000;
// The BattleWork::m_BattleFlags bit that GuardOn and GuardOff set and clear.
const u32 BATTLE_FLAG_GUARD = 4;
// BattleWork::m_BattleFlags2 (no script constants; names invented).
// The status icons over the units are shown, and the act waits for them; the two are switched together as
// BATTLE_FLAG2_STATUS_EFFECT (OnStatusEffect).
const u32 BATTLEFLAG2_STATUS_DISP = 0x1;
const u32 BATTLEFLAG2_STATUS_WAIT = 0x2;
const u32 BATTLE_FLAG2_STATUS_EFFECT = BATTLEFLAG2_STATUS_DISP | BATTLEFLAG2_STATUS_WAIT;
// The star points collected in the battle are shown.
const u32 BATTLEFLAG2_STAR_POINT_DISP = 0x4;
// The act is over and its last messages run.
const u32 BATTLEFLAG2_ACT_END = 0x8;
// Shows the status icons, and the items the units hold, for one frame whatever else is set (DispMain clears
// them).
const u32 BATTLEFLAG2_FORCE_STATUS_ICONS = 0x10000;
const u32 BATTLEFLAG2_FORCE_ITEM_ICONS = 0x20000;
// DispFlagNoGfxSubParam.
const u32 BATTLE_FLAG2_NO_GFX_SUB_PARAM = 0x40000;
// The warnings that Mario or the partner is low on HP are off.
const u32 BATTLE_FLAG2_NO_PINCH_DANGER = 0x80000;

// The charm that Merlee's magic works in a battle (PouchData::majinaiEffect; BattleWork::m_MajinaiDone once it
// has shown): more attack, more defense, more star points, more coins; 0 for none.
const u8 MAJINAI_POWER_UP = 1;
const u8 MAJINAI_DEFENCE_UP = 2;
const u8 MAJINAI_EXP_UP = 3;
const u8 MAJINAI_COIN_UP = 4;

/** An entry of BattleWork::m_PhaseMoveTable: a unit and the key it is sorted by. */
struct PhaseMoveEntry {
    s32 m_UnitId;
    s32 m_Priority;
};

/** What the battle keeps for each side (BattleWork::m_Alliances, indexed by BTL_BELONG_*). */
struct BattleAlliance {
    // What makes the side lose (BATTLE_LOSS_*; 0: it cannot lose; CommandWork::checkConcluded).
    u32 m_LossCondition;  // 0x0
    s32 m_FaceDirection;  // 0x4: the direction the side's units face by default
    // Set by CommandWork::checkConcluded when the side has lost.
    bool m_Defeated;  // 0x8
    u8 pad_9[0xc - 0x9];
};
static_assert(sizeof(BattleAlliance) == 0xc, "BattleAlliance layout");
static_assert(offsetof(BattleAlliance, m_Defeated) == 0x8, "BattleAlliance layout");
// BattleAlliance::m_LossCondition bits (names invented): every unit that can act is out, or
// every leader (UNITATTR_Leader) is.
const u32 BATTLE_LOSS_ALL_UNITS = 0x1;
const u32 BATTLE_LOSS_LEADERS = 0x2;

// BattleSetData::m_Flags, from the battle's data. The names are invented, but for BOSS,
// USE_ITEM_OFFSET_POSITION and OBJECT_FALL_TUB_UNDEFAULT, which follow the script natives that test them. No
// running away, and the stage closes behind the player.
const u32 BATTLESET_FLAG_NO_ESCAPE = 0x10;
// The chances of Merlee's charms are the ones of an event battle (the *_RATE_EVENT parameters).
const u32 BATTLESET_FLAG_MAJINAI_EVENT_RATE = 0x20;
// The story goes on after a defeat: no game over, and Mario keeps 1 HP.
const u32 BATTLESET_FLAG_LOSS_ALLOWED = 0x40;
// The battle gives 100% more coins.
const u32 BATTLESET_FLAG_COIN_UP = 0x100;
// The statue and the meteorite do not fall (_object_fall_lots_type).
const u32 BATTLESET_FLAG_OBJECT_FALL_NO_BIG = 0x200;
const u32 BATTLESET_FLAG_USE_ITEM_OFFSET_POSITION = 0x400;
const u32 BATTLESET_FLAG_OBJECT_FALL_TUB_UNDEFAULT = 0x800;
// Luigi does not come to the audience.
const u32 BATTLESET_FLAG_NO_LUIGI = 0x1000;
// The background is set up at once, as after a first strike, and does not come in.
const u32 BATTLESET_FLAG_BACKGROUND_NO_ENTRY = 0x2000;
// Mario and the partner do not come in: they start hidden off the stage.
const u32 BATTLESET_FLAG_PLAYER_NO_ENTRY = 0x100000;
// The enemies do not hold the items the set gives them.
const u32 BATTLESET_FLAG_NO_POSSESSION_ITEM = 0x200000;
// The stage's seats start still instead of held at the start of their opening (StageWork::init).
const u32 BATTLESET_FLAG_SEAT_STILL = 0x400000;
// The ring's jump and hammer are off (CommandWork::makeActClassTable).
const u32 BATTLESET_FLAG_NO_JUMP = 0x1000000;
const u32 BATTLESET_FLAG_NO_HAMMER = 0x2000000;
// No partner change in the operation menu (CommandWork::makeOperationTable).
const u32 BATTLESET_FLAG_NO_CHANGE_PARTY = 0x4000000;
// 0x10000000 is fld::npc::NPC_ENCOUNT_NO_FIRST_STRIKE_SKIP (wld/fld/npc/npc.h).
const u32 BATTLESET_FLAG_BOSS = 0x20000000;
// The lesson of the action command master.
const u32 BATTLESET_FLAG_AC_MASTER = 0x40000000;

// A map object a battle set places (BgSetAttackData::m_Mobjs): a stage object's fixed data.
using BgSetMobj = StageObjectFixData;

/** One battle stage: its models, its objects and its scripts. */
struct BgSetAttackData {
    // The stage the set belongs to (the btl native GetBattleSetStageName).
    const char* m_StageName;
    // The battle map's model and a second one shown with it (null or "" for none; the first is then
    // the stage set's own).
    const char* m_SubStageModelName;  // 0x8
    const char* m_StageModelName;     // 0x10
    u8 pad_18[0x20 - 0x18];
    const char* m_StageId;  // 0x20
    // The map objects the set places.
    u32 m_MobjNum;       // 0x28
    // The map objects themselves (StageWork::init turns the sides' belonging into the area's own).
    BgSetMobj* m_Mobjs;  // 0x30
    // The emission of the battle coins' materials on the set's stage (Item::setupModel).
    f32 m_CoinEmission;  // 0x38
    u8 pad_3c[0x40 - 0x3c];
    const char* m_WeaponA1P;
    const char* m_WeaponA1E;
    const char* m_WeaponA1;
    const char* m_WeaponBP;
    const char* m_WeaponBE;
    const char* m_WeaponB;
    // The functions of the stage's script StageWork::init runs: the set's start ("stg_init_evt")
    // and the control of the objects of each area (A1, A2 and B for each side and both sides,
    // C), run only when the area has objects.
    const char* m_InitEvent;      // 0x70
    // The functions knocking each wall row over (StageWork::aftereffect), "_object_turn_event_*"
    // without one.
    const char* m_A1FallEvent;    // 0x78
    const char* m_A2FallEvent;    // 0x80
    const char* m_BFallEvent;     // 0x88
    const char* m_A1CtrlEvent;    // 0x90
    const char* m_A2CtrlEvent;    // 0x98
    const char* m_BCtrlEvent;     // 0xa0
    const char* m_CCtrlEvent;     // 0xa8
    u8 pad_b0[0xb4 - 0xb0];
    // Nonzero: the set has no A1 / A2 / B walls to knock over (StageWork::init marks them all
    // down).
    s32 m_NoWallA1;  // 0xb4
    s32 m_NoWallA2;  // 0xb8
    s32 m_NoWallB;   // 0xbc
};
static_assert(offsetof(BgSetAttackData, m_NoWallB) == 0xbc, "BgSetAttackData layout");

/** A unit of a battle set's group. */
struct BattleSetUnit {
    // The UNITKIND_* name, the unit's entry in data::g_UnitFixDataTable.
    const char* m_Kind;
    // The units are 0x40 bytes apart (AudienceWork::requestTurnEvents walks them).
    u8 pad_8[0x38 - 0x8];
    // The items the unit may hold or drop, a table of data::g_UnitItemListTable by its name.
    const char* m_ItemDropTable;  // 0x38
};
static_assert(offsetof(BattleSetUnit, m_ItemDropTable) == 0x38, "BattleSetUnit layout");

/** The group of enemies of a battle set (BattleSetData::m_Group). */
struct BattleSetGroup {
    // The group's id (the btl native GetBattleSetGroupId).
    const char* m_Id;
    u8 pad_8[0x24 - 0x8];
    // How many units the group has. It also picks the rate that scales their star points for
    // the levels above Mario's (btl::unit::GetExp: 0 to 2 for 1.0, 3 for 1.1, 4 for 1.3, more for 1.5).
    s32 m_UnitNum;
    // The group's units; the first one's kind gives the escape rate (btl::_get_escape_rate).
    const BattleSetUnit* m_Units;  // 0x28
    u8 pad_30[0x38 - 0x30];
    // The weights of what the battle drops (DecideBattleRewards): an item an enemy holds
    // (m_HeldItemWeight), one from the enemies' drop tables (m_RandomItemWeight), or nothing. The two
    // item weights are 0 before "STG0_16" and grow with each equipped ITEM_BADGE_ITEM_DERU.
    s32 m_HeldItemWeight;  // 0x38
    s32 m_RandomItemWeight;   // 0x3c
    s32 m_NoItemWeight;     // 0x40
    u8 pad_44[0x48 - 0x44];
    // The names of the coin drop tables (BattleCoinDropRate, in "wld::btl::data::s_Data") for
    // Mario's HP and FP.
    const char* m_HpCoinTable;  // 0x48
    const char* m_FpCoinTable;  // 0x50
    s32 m_StarPointBonus;       // 0x58: bonus star points/coins at battle end
};
static_assert(sizeof(BattleSetGroup) == 0x60, "BattleSetGroup layout");
static_assert(offsetof(BattleSetGroup, m_StarPointBonus) == 0x58, "BattleSetGroup layout");

/**
 * One row of a coin drop table, for a share of Mario's HP or FP up to m_Percent (a row with
 * m_Percent 0 ends the table): with m_Chance percent, m_Rolls rolls of m_RollChance percent
 * each drop a coin.
 */
struct BattleCoinDropRate {
    s32 m_Percent;
    s32 m_Chance;
    s32 m_Rolls;
    s32 m_RollChance;
};

// BattleSetData is in wld/btl/battle_set_data.h.

/**
 * What a partner's unit keeps between battles and partner changes (BattleWork::m_PartyKeep,
 * 0x94 bytes): its size, statuses and the turns its commands stay disabled.
 */
struct BattlePartyKeep {
    f32 m_StatusMg;
    unit::UnitStatus m_Status;
    u32 m_StatusFlags;  // 0x8c
    u16 m_SkillDisableTurn;
    u16 m_ItemDisableTurn;
};
static_assert(sizeof(BattlePartyKeep) == 0x94, "BattlePartyKeep layout");
static_assert(offsetof(BattlePartyKeep, m_StatusFlags) == 0x8c, "BattlePartyKeep layout");
// The battle's own numbers of the partners (TransPartyId; the index of BattleWork::m_PartyKeep). Their order
// is not that of the pouch's pouch::PARTY_*.
const s32 BATTLE_PARTY_CHRISTINE = 0;
const s32 BATTLE_PARTY_NOKOTAROU = 1;
const s32 BATTLE_PARTY_YOSHI = 2;
const s32 BATTLE_PARTY_CLAUDA = 3;
const s32 BATTLE_PARTY_VIVIAN = 4;
const s32 BATTLE_PARTY_BARREL = 5;
const s32 BATTLE_PARTY_CHUCHURINA = 6;
const s32 PARTY_KEEP_MAX = 7;

// FieldBattleInfo is in wld/btl/battle_set_data.h.

/**
 * Rolls what the battle `info` sets up drops: the coins for Mario's HP and FP and the item
 * (BattleSetData::m_HpCoin, m_FpCoin, m_SetItem1).
 */
void DecideBattleRewards(FieldBattleInfo* info);

/**
 * One status change message waiting to be shown (BattleWork::m_StatusChangeMsgs, one per status;
 * BattleStatusChangeMsgSetAnnouce).
 */
struct StatusChangeMsg {
    s32 m_Type;  // the status, -1: none
    // STATUS_CHANGE_MSG_*: whose status changed.
    u32 m_Flags;
    // The time left to show the message.
    f32 m_Timer;
    s32 m_Strength;
    s32 m_UnitId;
    s32 m_Changed;
    // The oldest queued change shows first (StatusChangeInfo::m_Serial).
    u32 m_Serial;
};

// StatusChangeMsg::m_Flags.
const u32 STATUS_CHANGE_MSG_MARIO = 1;
const u32 STATUS_CHANGE_MSG_PARTY = 2;
const u32 STATUS_CHANGE_MSG_OTHER = 4;
// The size of BattleWork::m_StatusChangeMsgs.
const s32 STATUS_CHANGE_MSG_MAX = 33;

/** A unit entered to run a data event after the reactions (BattleWork::m_AfterReactions). */
struct AfterReaction {
    s32 m_UnitId;     // the unit's index, -1 for a free entry
    s32 m_DataIndex;  // the event's index in the unit's data table
};

// Bits of BattleWork::m_BadgeEquippedFlags, by the item id of the badge (BTLUNIT::unequipItem sets them).
const u32 BATTLE_BADGE_QUICK_CHANGE = 1 << 0;
const u32 BATTLE_BADGE_HP_MIERU = 1 << 1;
const u32 BATTLE_BADGE_TIMING_OSHIEERU = 1 << 2;
const u32 BATTLE_BADGE_HEART_DERU = 1 << 3;
const u32 BATTLE_BADGE_FLOWER_DERU = 1 << 4;
const u32 BATTLE_BADGE_COIN_COIN = 1 << 7;
const u32 BATTLE_BADGE_PIKKYORO_R = 1 << 8;
const u32 BATTLE_BADGE_PIKKYORO_Y = 1 << 9;
const u32 BATTLE_BADGE_PIKKYORO_B = 1 << 10;
const u32 BATTLE_BADGE_PIKKYORO_G = 1 << 11;
const u32 BATTLE_BADGE_PIKKYORO_P = 1 << 12;

/**
 * The work of the battle that runs (g_BattleWork): its sequence, its units and its other works and managers.
 */
class BattleWork {
public:
    /** The unit with index `id`, or null. */
    unit::BTLUNIT* getUnit(s32 id) {
        if (id >= 0 && id < UNIT_MAX) {
            return m_Units[id];
        }
        return nullptr;
    }

    /** Switches the partner to the one chosen in the command menu; the new partner's unit, or null. */
    unit::BTLUNIT* changeParty();

    /** The index of the first unit of side `belong` and kind `kind`, or -1. */
    s32 findUnit(s32 belong, s32 kind) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && unit->m_Belong == belong && unit->m_KindId == kind) {
                return i;
            }
        }
        return -1;
    }

    /** The pouch's party id of a partner's UNITKIND_* name, its lecture stand-in's included. */
    s32 getPartyId(std::string kind);

    /** Mario: the player's unit of UNITKIND_MARIO. */
    unit::BTLUNIT* getMario() {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && unit->m_KindId == UNITKIND_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                return unit;
            }
        }
        return nullptr;
    }

    /** The partner: the player's unit of UNITKIND_PARTY that is not a stand-in. */
    unit::BTLUNIT* getParty() {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
                unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                return unit;
            }
        }
        return nullptr;
    }

    // A battle is up (wld::btl::Update runs it only then).
    bool m_Active;  // 0x0
    // The battle's sequence runs (the units and the stage move only then).
    bool m_Running;  // 0x1
    // The field's music keeps playing in the battle (btl::SetContinueFieldBGM).
    bool m_ContinueFieldBGM;
    bool m_ContinueFieldEnv;  // 0x3
    s32 m_Turn;
    // The step of the check that ends a unit's burning at the start of a turn (CommandWork::seqTurn).
    s32 m_FireCheckStep;  // 0x8
    // BATTLE_STAGE_*: the battle's top-level step (GameCube TTYD's SEQ_UNKNOWN).
    s32 m_SeqStage;  // 0xc
    BattleAlliance m_Alliances[3];  // 0x10
    u8 pad_34[0x38 - 0x34];
    unit::BTLUNIT* m_Units[UNIT_MAX];
    // The units' indices in the order they act; -1 ends the list (changeParty puts the new
    // partner in the old one's place).
    s32 m_UnitOrder[UNIT_MAX];  // 0x238
    // The units whose phase events run this phase, from left to right (MakePhaseEventTable); a unit
    // of -1 once its event has run, or for none (GameCube TTYD's phaseEvtTable).
    // FAKE: the union with the flat view: the code of CommandWork::seqEnd and seqFirstAct depends on it.
    union {
        s32 m_PhaseEventTable[UNIT_MAX * 2];  // 0x338
        PhaseMoveEntry m_PhaseMoveTable[UNIT_MAX];
    };
    // The unit attacking now.
    s32 m_AttackUnitId;
    // The unit BTLID_LECTURE means.
    s32 m_LectureUnitId;
    // BATTLEFLAG_*
    u32 m_BattleFlags;
    // More battle flags; DispMain clears bits 16 and 17 every frame.
    u32 m_BattleFlags2;  // 0x544
    // The frames the running step of the sequence still waits: the curtain and the entries of the
    // first act (CommandWork::seqFirstAct), the rule message of the Glitz Pit (seqTurn).
    f32 m_SeqWaitTimer;  // 0x548
    s32 m_StoredExp;
    // The star points the display shows (ui::UIStarPoint counts it toward m_StoredExp) and the
    // time it has counted since.
    s32 m_ShownExp;    // 0x550
    f32 m_ExpCountTime;  // 0x554
    // The steps of the sequence's levels (GameCube TTYD's seq*Value): the set-up, the first
    // strike, the turn (BTLSEQ_TURN_*), the phase (BTLSEQ_PHASE_*), a unit's move in the phase
    // (BTLSEQ_MOVE_*), its act (BTLSEQ_ACT_*) and the end (BTLSEQ_END_*).
    s32 m_SeqInit;      // 0x558
    s32 m_SeqFirstAct;  // 0x55c
    s32 m_SeqTurn;      // 0x560
    s32 m_Phase;        // 0x564
    s32 m_SeqMove;      // 0x568
    s32 m_SeqAct;       // 0x56c
    s32 m_SeqEnd;       // 0x570
    u8 pad_574[0x578 - 0x574];
    FieldBattleInfo* m_FieldBattleInfo;
    FieldBattleInfo m_FieldBattleInfos[4];  // 0x580
    s32 m_FieldBattleInfoIndex;             // 0x18e0
    // What keeps the status window up (updateStatusWindow): the epilogue, a lecture, the system,
    // the script (btl::ui::StatusWindowOn/Off); and whether it shows the AP recovery.
    bool m_StatusWindowEpilogue;
    bool m_StatusWindowLecture;
    bool m_StatusWindowSystem;
    bool m_StatusWindowOn;
    bool m_StatusWindowAPRecovery;
    u8 pad_18e9[0x18ec - 0x18e9];
    u32 reserved_18ec;
    // What each partner keeps of its unit between battles and partner changes, by party number
    // (TransPartyId; BTLUNIT::setParamToPouch and setParamFromPouch).
    BattlePartyKeep m_PartyKeep[PARTY_KEEP_MAX];  // 0x18f0
    // The tattles read in this battle, one bit per tattle data index (ui::hud::SetMonosiriFlag,
    // IsMonosiriDone).
    u32 m_MonosiriFlags[8];  // 0x1cfc
    // The badges Mario has on, BATTLE_BADGE_* (the GameCube release's badgeEquippedFlags).
    u32 m_BadgeEquippedFlags;  // 0x1d1c
    // The action record (GameCube TTYD's BattleActRecord, a u32 each here) that the Glitz Pit's
    // battle conditions are judged by (BtlActRec_JudgeRuleKeep, BtlActRec_JudgeTurnRuleKeep).
    u32 m_MarioJumpMoves;        // 0x1d20
    u32 m_MarioHammerMoves;      // 0x1d24
    u32 m_MarioSpecialAttacks;   // 0x1d28
    u32 m_MarioSpecialSupports;  // 0x1d2c
    u32 m_MarioDamageTaken;      // 0x1d30
    u32 m_PartyDamageTaken;      // 0x1d34
    u32 m_MarioHitsTaken;        // 0x1d38
    u32 m_PartyHitsTaken;        // 0x1d3c
    u32 m_RenzokuJumpCount;
    u32 m_MarioAtItemUseCount;
    u32 m_MarioSpItemUseCount;
    u32 m_PartyAtItemUseCount;
    u32 m_PartySpItemUseCount;
    u32 m_MarioPartyChanges;       // 0x1d54
    u32 m_PartyPartyChanges;       // 0x1d58
    u32 m_MarioAudienceAttacks;    // 0x1d5c
    u32 m_PartyAudienceAttacks;    // 0x1d60
    u32 m_MarioAppeals;            // 0x1d64
    u32 m_PartyAppeals;            // 0x1d68
    u32 m_MarioFpSpent;            // 0x1d6c
    u32 m_MarioFpMoves;            // 0x1d70
    u32 m_PartyFpSpent;            // 0x1d74
    u32 m_PartyFpMoves;            // 0x1d78
    u32 m_MarioCharges;            // 0x1d7c
    u32 m_PartyCharges;            // 0x1d80
    u32 m_MarioSuperCharges;       // 0x1d84
    u32 m_PartySuperCharges;       // 0x1d88
    // The runs from battle, Mario's [0] and the partner's [1].
    u32 m_Escapes[2];              // 0x1d8c
    u32 m_PartyAttackMoves;        // 0x1d94
    u32 m_PartySupportMoves;       // 0x1d98
    u32 m_TurnCount;               // 0x1d9c
    s32 m_SuccessCountAC;
    s32 m_FailedCountAC;
    // How often Mario took burn damage at the start of a turn (BSE_TurnFirstProcessEffectMain).
    s32 m_MarioFireDamageCount;  // 0x1da8
    // How often the partner did. BtlActRec_JudgeTurnRuleKeep reads the two for the conditions
    // BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN and _PARTY_, so they may count more than burns.
    s32 m_PartyFireDamageCount;  // 0x1dac
    // The units whose data event runs after the reactions of an attack (btl::unit
    // AfterReactionEntry); a unit is entered once, free entries have m_UnitId -1.
    AfterReaction m_AfterReactions[UNIT_MAX];
    // The status change messages, by status, the text of the one shown, and the statuses whose
    // messages are not shown (bit per status).
    StatusChangeMsg m_StatusChangeMsgs[STATUS_CHANGE_MSG_MAX];  // 0x1fb0
    char m_StatusChangeText[0x2450 - 0x234c];  // 0x234c
    u64 m_StatusChangeMsgMask;  // 0x2450
    // The frames to the next pinch sound (CommandWork::checkPinchStatus).
    f32 m_PinchSoundTimer;  // 0x2458
    // Set by btl::MajinaiPowerupDone and MajinaiDefenseupDone once the charm has taken effect.
    s32 m_MajinaiDone;  // 0x245c
    // The frames since m_NanikaLuckEvent started in the first act, counted up to 300 (seqFirstAct).
    f32 m_NanikaLuckTimer;  // 0x2460
    u8 pad_2464[0x24a4 - 0x2464];
    // The turns Mario's jump, hammer and item commands stay disabled (DisableMarioCommand).
    s32 m_MarioJumpDisableTurn;
    s32 m_MarioHammerDisableTurn;
    s32 m_MarioItemDisableTurn;
    // What Mario's status display shows for STATUS_NO_JUMP and STATUS_NO_HAMMER.
    s32 m_MarioJumpDisableDisp;
    s32 m_MarioHammerDisableDisp;
    u32 reserved_24b8;
    u8 pad_24bc[0x24c0 - 0x24bc];
    // The event the nanika luck runs (the turn's lucky event of the stage).
    as::ContextHandle m_NanikaLuckEvent{nullptr};  // 0x24c0
    // The items set aside to be used, "ITEM_NULL" for none; consumeReserveItems takes them out
    // of the pouch.
    std::string m_ReserveItems[4];  // 0x24d8
    // The sound of the first strike.
    snd::VoiceHandle m_FirstActSe;  // 0x2538
    // Nonzero when the action command of Frankly's lecture succeeded (CheckSacFrankliACResult).
    s32 m_SacFrankliACResult;
    u32 m_LectureFlags;
    // The message window of the lecture, which goes on once an audience attack is chosen.
    s32 m_LectureMessage;  // 0x2550
    // The action-command master mode (BTLLECTURE_AC_MASTER_MODE_*) and the action chosen in it.
    s32 m_ACMasterSelectAction;
    s32 m_ACMasterMode;
    // The unit models set up so far this frame (the models' Init state sets up at most 100).
    s32 m_ModelSetupCount = 0;  // 0x255c
    f32 m_GameSpeed;
    u8 pad_2564[0x2568 - 0x2564];
    CommandWork* m_Command;
    AudienceWork* m_Audience;
    StageData* m_StageData;
    StageWork* m_StageWork;
    ACWork* m_AC;
    BattleCamera* m_Camera;
    // The managers of the battle's objects: items (such as sac::CreateStarModel's stars), units' models, map
    // objects and maps, each run every frame, and the list of the others.
    chr::Manager* m_ItemManager;  // 0x2598
    chr::Manager* m_MobjManager;               // 0x25a0: the map objects (btl::MobjHandle)
    unit::ModelManager* m_UnitModelManager;  // 0x25a8: the unit models (btl::ModelHandle)
    map::Manager* m_MapManager;  // 0x25b0: the battle map (btl::map natives)
    // What owns the battle's effects (effect::Entry).
    effect::EffectManager* m_EffectManager;  // 0x25b8
    ui::Manager* m_UIManager;

    /**
     * Shows or hides the status window by the m_StatusWindow* flags, and lowers the music while something
     * talks.
     */
    bool updateStatusWindow();

    /**
     * The battle's set-up from the field's info (BattleInit), the first turn's set-up and the end of the
     * battle (BattleEnd).
     */
    void init(FieldBattleInfo* info);
    void start();
    void end();
    /**
     * Frees the battle's works, managers and message windows and, after the Action Command lesson, puts the
     * pouch back. Name invented.
     */
    void freeWork();
    /** One frame of the battle; false once it has ended. */
    bool main();
    /** Resets the field battle info when a map is entered. */
    void onEnterField();
    /** The map is left: the caption goes, and badges that enemies stole and kept go to the badge shop. */
    void onExitField();
    /** The UNITKIND_PARTY_* name of party id `partyId`. */
    std::string getPartyKind(s32 partyId);
    /** Runs the data events entered in m_AfterReactions; true while one runs. */
    bool afterReactionMain();
    /** Takes the reserved items out of the pouch (BattleConsumeReserveItem). */
    void consumeReserveItems();
    /** Whether the charm (majinai) of the turn takes effect, and its effect. */
    u8 checkMajinai();
    /** The coins and items the battle drops for `npc` (btl::Drop). */
    void drop(const fld::npc::NpcHandle& npc);
};
static_assert(offsetof(BattleWork, m_Audience) == 0x2570, "BattleWork layout");
static_assert(offsetof(BattleWork, m_AC) == 0x2588, "BattleWork layout");
// BattleActionCommandCheckDefence reads both.
static_assert(offsetof(BattleWork, m_BattleFlags) == 0x540, "BattleWork layout");
static_assert(offsetof(BattleWork, m_SeqWaitTimer) == 0x548, "BattleWork layout");
static_assert(offsetof(BattleWork, m_NanikaLuckTimer) == 0x2460, "BattleWork layout");
static_assert(offsetof(BattleWork, m_ACMasterMode) == 0x2558, "BattleWork layout");

/** Sets up, runs each frame and ends the battle system with the field. */
void Initialize();
void Update();
void Finalize();
/**
 * Takes every unit but Mario and the partners off the screen, by its "lvup_delete" event or at once, and
 * hides the stage's body (the native _disable_enemy_unit_disp).
 */
void DisableEnemyUnitDisp();
/** Sets up the battle's units from the battle set (Btl_UnitSetup). */
bool UnitSetup();

// The battle.
extern BattleWork* g_BattleWork;

/** The partner (BattleGetPartyPtr). */
unit::BTLUNIT* GetParty(BattleWork* work = g_BattleWork);
extern util::FastAllocLite<unit::BTLUNIT, 0> g_UnitPool;
extern util::FastAllocLite<unit::UNITPARTS, 0> g_PartsPool;

/**
 * The index of the unit a script means by `id`: a unit index, or one of the unit::BTLID_* values resolved for
 * the script running in `context`.
 */
s32 BattleTransID(as::Context* context, s64 id);

// The stage sets (PouchData::batStageSet), named after their sounds ("_Gymnasium" and so on). The stage grows
// with Mario's rank.
const s32 STAGE_SET_GYMNASIUM = 0;
const s32 STAGE_SET_SMALL_THEATER = 1;
const s32 STAGE_SET_LARGE_THEATER = 2;
const s32 STAGE_SET_OPERA_HOUSE = 3;

/** Moves `pos` by `distance` on the XZ plane in direction `angle` (degrees, 0 along -Z, 90 along +X). */
void MovePos(f32 distance, f32 angle, math::Vec3& pos);

/** Moves `*x` and `*z` by `distance` in direction `angle` (degrees, as MovePos). */
void MovePos(f32 distance, f32 angle, f32* x, f32* z);

// The last two curves of IntplSub.
const s32 INTPLSUB_SIN_ACCEL = 13;  // the curve of math::MOVE_TYPE_SIN_ACCEL
const s32 INTPLSUB_SIN_DECEL = 14;  // the curve of math::MOVE_TYPE_SIN_DECEL

/**
 * The value between `start` and `end` at frame `cur` of `steps` along the curve `mode`; `end` once the frames
 * are over. The curves 0 to 12 are those of math::MOVE_TYPE_* (without MOVE_TYPE_BURURUN_DECEL); the last two
 * are INTPLSUB_SIN_ACCEL and INTPLSUB_SIN_DECEL.
 */
f32 IntplSub(s32 mode, f32 start, f32 end, s32 cur, s32 steps);

/**
 * The pose of `type` in a part's pose table among its first STATUS_NORMAL entries, or its STATUS_NORMAL pose.
 */
const char* SearchPoseTable(const data::BATTLEPOSE* table, s32 type);

/** The display's frame: every unit's, the rainbow colour's, the audience's, then the camera's. */
void DispMain();

/**
 * A spline through `n` points: the times of the points along it and the table of its second derivatives, and
 * its point at time `t`.
 */
void SplineMakeTable(s32 n, math::Vec3* points, f32* times, math::Vec3* table);
void SplineGetValue(math::Vec3* out, f32 t, s32 n, math::Vec3* points, f32* times, math::Vec3* table);

/** The party number 0-6 of a partner's UNITKIND_* name, 0 for any other. */
s32 TransPartyId(const std::string& kind);

/** The units of a first strike: the one striking and the one struck. */
// FAKE: noescape: tells the compiler that the function does not keep the two addresses.
void GetFirstAttackUnit(unit::BTLUNIT** __attribute__((noescape)) attacker,
                        unit::BTLUNIT** __attribute__((noescape)) target);

namespace unit {
/** Runs the common battle script's HP or FP recovery event for `unit`. */
void RunRecoverHpEvent(BTLUNIT* unit, s32 amount);
void RunRecoverFpEvent(BTLUNIT* unit, s32 amount);
/**
 * The sound `name` with the unit's size ("_Big", "_Small") and m_SoundSignalAddName added, when the sound
 * data has it.
 */
std::string GetSoundSignalName(BTLUNIT* unit, const char* name);
}  // namespace unit

namespace sac {
/**
 * Creates the crystal star item `star` at (x, y, z) at `scale`, with its rising sparkles unless `noEffect`.
 */
item::ItemHandle CreateStarModel(f32 x, f32 y, f32 z, f32 scale, s32 star, bool noEffect);
}  // namespace sac

/** Declares the attack of the acting unit's weapon to every unit it targets. `index` is not used. */
void BattleAttackDeclareAll(s32 index);
/** Declares an attack on the unit with index `*unit`. `parts` is not used. */
void BattleAttackDeclare(s32* unit, s32* parts);
/** Ends the declared attack for every unit. `index` is not used. */
void BattleAttackEndAll(s32 index);

namespace data {
struct WEAPON;
}  // namespace data

/**
 * The counter a part gives an attack (BattleCheckCounter; the GameCube release's CounterWork,
 * laid out anew). The flags say what the counter does to the attacker.
 */
struct CounterWork {
    bool m_AttackHits = false;      // 0x00: cleared when a contact hazard stops the attack
    bool m_Payback = false;         // 0x01
    bool m_Burn = false;            // 0x02
    bool m_Poison = false;          // 0x03
    bool m_Electric = false;        // 0x04
    bool m_Freeze = false;          // 0x05
    bool m_HoldFast = false;        // 0x06
    bool m_ReturnPostage = false;   // 0x07
    s32 m_Type = 0;                 // 0x08: BTL_CODE_COUNTERDMG_*
    s32 m_Result = 0;               // 0x0c: m_Type with BTL_CODE_FLAG_LASTATTACK
    s32 m_Count = 0;                // 0x10
    s32 m_HitEvent = 0;             // 0x14
    bool m_PrinceMash = false;      // 0x18: Prince Mush's counter
};
static_assert(sizeof(CounterWork) == 0x1c, "CounterWork layout");
static_assert(offsetof(CounterWork, m_HoldFast) == 0x6, "CounterWork layout");
static_assert(offsetof(CounterWork, m_PrinceMash) == 0x18, "CounterWork layout");

// The patterns of a damage that weapon::ATTACKPATTERN_* does not have (names invented).
const u32 DAMAGE_PATTERN_HEAL_NUMBER = 28;  // the numbers and sounds of a recovery show the loss
const u32 DAMAGE_PATTERN_NO_EVENT = 29;     // the target does not react (no damage event)
const u32 DAMAGE_PATTERN_STATUS = 30;       // poison's damage: no ice sound on a frozen target

/** The damage of the GameCube release's battle_damage.c (see src/wld/btl/battle_damage.cpp). */
void BattleDamageDirect(s32 attackerId, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage, s32 fpDamage,
                        s32 statusResult, u32 result, u32 pattern, s32 unused, u32 soundKind, bool canWake, s32 sourceId,
                        u32 soundFlags);
void BattleDamageSound(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage,
                       s32 fpDamage, s32 statusResult, u32 result, u32 pattern, u32 soundKind, u32 soundFlags);
void CheckDamageCodeEmergencyRevival(unit::BTLUNIT* unit, u32* flags);
u32 BattleSetStatusDamageFromWeapon(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                                    data::WEAPON* weapon, u32 flags);
bool BattleSetStatusDamage(u32* result, unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                           u32 special, u32 type, s32 rate, s32 levelDiff, s32 turn, u32 strength);
s32 BattlePreCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                         data::WEAPON* weapon, u32 flags);
s32 BattleCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                      u32 flags);
s32 BattleCheckCounter(CounterWork* work, unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                       data::WEAPON* weapon, u32* flags);
s32 BattleCalculateDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                          u32* result, u32 flags);

/**
 * Judge the Glitz Pit's battle condition from the action record: at the start of each turn and when the
 * battle ends.
 */
void BtlActRec_JudgeTurnRuleKeep();
void BtlActRec_JudgeRuleKeep();

// EnemyItemEvent::m_Kind: no item use, and the item's event.
const s32 ENEMY_ITEM_EVENT_NONE = -10000000;  // unit::UNITWORK_INT
const s32 ENEMY_ITEM_EVENT_USE = -260000000;  // unit::UNITWORK_STRING
/** What BattleEnemyUseItemCheck returns: the kind, and the name of the item's event. */
struct EnemyItemEvent {
    s32 m_Kind;
    const char* m_Name;

    EnemyItemEvent() : m_Kind(0), m_Name(nullptr) {}
    EnemyItemEvent(s32 kind, const char* name) : m_Kind(kind), m_Name(name) {}
    EnemyItemEvent(const EnemyItemEvent& other) : m_Kind(other.m_Kind), m_Name(other.m_Name) {}
};
static_assert(sizeof(EnemyItemEvent) == 0x10, "EnemyItemEvent layout");
/** The event of the item `unit` holds if it uses it this turn. */
EnemyItemEvent BattleEnemyUseItemCheck(unit::BTLUNIT* unit);

/** The unit the script running in `context` means by `id`, or null. */
inline unit::BTLUNIT* GetUnit(as::Context* context, s32 id) {
    s32 index = BattleTransID(context, id);
    return g_BattleWork->getUnit(index);
}

/** The unit a native's script means by `id`, or null. */
inline unit::BTLUNIT* GetUnit(s32 id) {
    s32 index = BattleTransID(as::Context::current(), id);
    return g_BattleWork->getUnit(index);
}

}  // namespace btl
}  // namespace wld
