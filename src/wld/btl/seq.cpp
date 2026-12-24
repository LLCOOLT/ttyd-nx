// A turn of the battle, from the top down (after GameCube TTYD's battle_seq.c):
// - seqTurn: what happens before the units move: poison and burns, regeneration and badges, then every status counts
//   down one turn.
// - seqPhase: the phases of the turn: the map objects, Mario's side, the enemies.
// - seqMove: the moves of one phase: whose turn it is, and whether the phase is over.
// - seqAct: one act of one unit: the command, the attack and the audience's reaction.
// Each runs once a frame and keeps its step in the BattleWork; wld/btl/seq/steps.h lists the steps. The set-up and the
// end of the battle are in seq_phase.cpp.

#include <cstring>
#include <random>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/charge_component.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/snd.h"
#include "ui/hud/message_window.h"
#include "ui/hud/monosiri.h"
#include "version.h"
// Kept (possibly original): nothing here uses it, but without it the code compiles differently.
#include "wld/chr/sync_bones.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/event.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/stage.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/target.h"
#include "wld/btl/unit/lecture/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/work.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {

using unit::BTLUNIT;

namespace ui {
/** Copies `text` into announcement `work` (src/wld/btl/ui/ui_model.cpp). */
void SetAnnounceText(Manager::Work& work, const char* text);
}  // namespace ui

namespace {

// The time the turn's recoveries wait before going on (60 frames after a badge's recovery or a
// regeneration).
f32 s_WaitTime;
// The events in which the black Shy Guys at the stage's nozzles go back (the player's side and the enemies').
as::ContextHandle s_NozzlePlayerEvent;
as::ContextHandle s_NozzleEnemyEvent;

/**
 * The Glitz Pit's rule messages, by rule type (BATTLERULETYPE_*), while Mario's rank ("GSW_TOU_MARIO_RANK")
 * is at most 10.
 */
const char* const s_ArenaRuleMessagesLow[69] = {
    "test",
    "stg3_tou_cp_011",
    "a",
    "stg3_tou_cp_012",
    "a",
    "stg3_tou_cp_014",
    "stg3_tou_cp_019",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_020",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_010",
    "a",
    "stg3_tou_cp_018",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_015",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_016",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_021",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_013",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_017",
    "a",
    "a",
    "a",
    "stg3_tou_cp_024",
    "stg3_tou_cp_023",
    "stg3_tou_cp_022",
    "a",
    "a",
    "stg3_tou_cp_101",
};
/** The rule messages once Mario's rank is above 10, until the champion's match. */
const char* const s_ArenaRuleMessagesHigh[69] = {
    "a",
    "stg3_tou_cp_001",
    "a",
    "stg3_tou_cp_002",
    "a",
    "stg3_tou_cp_004",
    "stg3_tou_cp_008",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_000",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_005",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_006",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_009",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_003",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_007",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_100",
};
/** The rule messages from the champion's match on (story point "STG3_34"). */
const char* const s_ArenaRuleMessagesChampion[69] = {
    "a",
    "stg3_tou_cp_041",
    "a",
    "stg3_tou_cp_042",
    "a",
    "stg3_tou_cp_044",
    "stg3_tou_cp_049",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_050",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_040",
    "a",
    "stg3_tou_cp_048",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_045",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_046",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_051",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_043",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "a",
    "stg3_tou_cp_047",
    "a",
    "a",
    "a",
    "stg3_tou_cp_054",
    "stg3_tou_cp_053",
    "stg3_tou_cp_052",
    "a",
    "a",
    "stg3_tou_cp_102",
};

/**
 * Runs `unit`'s event `event` with function `func` as its attack event, with `value` in the
 * event's first local work.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void RunRecoveryEvent(BTLUNIT* unit, const char* event, const char* func,
                                                            s32 value) {
    as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    if (handle.get() != nullptr) {
        unit->m_AttackEventContext = handle;
        handle->m_BattleUnitId = unit->m_Id;
        handle.get()->m_LocalWork[0] = value;
    }
}

/** As RunRecoveryEvent, the local word set through its integer reference (the command recoveries). */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void RunRecoveryEventInt(BTLUNIT* unit, const char* event, const char* func,
                                                               s32 value) {
    as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    if (handle.get() != nullptr) {
        unit->m_AttackEventContext = handle;
        handle->m_BattleUnitId = unit->m_Id;
        handle.get()->m_LocalWork[0].refInt() = value;
    }
}

/** The sound and, for Mario and the partner, the vibration of a recovery. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PlayRecoverySe(BTLUNIT* unit) {
    unit->playSePos("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    if (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) {
        unit->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    }
}

/** Whether the unit can be counted down: alive and with HP left. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsAlive(BTLUNIT* unit) {
    return unit->m_Status.m_KoTurn == 0 && unit->m_Hp >= 1;
}

/** Whether the unit is alive (not KO'd by its status) and has HP left. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool IsLiving(BTLUNIT* unit) {
    return !unit->checkStatus(STATUS_DEAD) && unit->m_Hp >= 1;
}

/** Counts the sleep down by a turn; true when it ended. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool CountDownSleep(BTLUNIT* unit) {
    s32 turn;
    s32 power;
    unit->getStatus(STATUS_SLEEP, &turn, &power);
    if (turn == 0) {
        return false;
    }
    if (turn > 1) {
        turn--;
    } else {
        turn = 0;
    }
    unit->m_Status.m_SleepTurn = turn;
    return turn == 0;
}

/** Counts a status kept in a turn and power pair down by a turn; true when it ended. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool CountDownStatusDirect(BTLUNIT* unit, s32 type,
                                                                 s32 unit::UnitStatus::* turnField,
                                                                 s32 unit::UnitStatus::* powerField) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    if (turn == 0) {
        return false;
    }
    turn = turn > 0 ? turn - 1 : turn + 1;
    unit->m_Status.*turnField = turn;
    unit->m_Status.*powerField = turn == 0 ? 0 : power;
    return turn == 0;
}

/** Counts status `type` of `unit` down by a turn, its power toward 0 as well; true when it ended. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool CountDownStatus(BTLUNIT* unit, s32 type, bool& counted) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    if (turn == 0) {
        return false;
    }
    counted = true;
    turn += turn < 0 ? 1 : -1;
    power += power < 0 ? 1 : -1;
    if (turn == 0) {
        power = 0;
    }
    unit->setStatus(type, turn, power);
    return turn == 0;
}

/** Counts status `type` of `unit` down by a turn, its power kept until the end; true when it ended. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline bool CountDownStatusTurn(BTLUNIT* unit, s32 type, bool& counted) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    if (turn == 0) {
        return false;
    }
    counted = true;
    turn += turn < 0 ? 1 : -1;
    if (turn == 0) {
        power = 0;
    }
    unit->setStatus(type, turn, power);
    return turn == 0;
}

/**
 * Whether the unit has a status: the turns of every status (the size, attack and defence changes by
 * the sign of their power, the lowering ones taken off), as BTLUNIT::isDispStatus for the ones shown.
 */
inline bool HasStatus(const BTLUNIT& unit) {
    s32 count = 0;
    count += unit.m_Status.m_SleepTurn;
    count += unit.m_Status.m_StopTurn;
    count += unit.m_Status.m_GuruguruTurn;
    count += unit.m_Status.m_PoisonTurn;
    count += unit.m_Status.m_ConfusionTurn;
    count += unit.m_Status.m_BiribiriTurn;
    count += unit.m_Status.m_DodgeTurn;
    count += unit.m_Status.m_FireTurn;
    count += unit.m_Status.m_FreezeTurn;
    count += unit.m_Status.m_SizeTurn > 0 ? unit.m_Status.m_SizeTurn : 0;
    count -= unit.m_Status.m_SizePower < 0 ? unit.m_Status.m_SizeTurn : 0;
    count += unit.m_Status.m_AttackPower > 0 ? unit.m_Status.m_AttackTurn : 0;
    count -= unit.m_Status.m_AttackPower < 0 ? unit.m_Status.m_AttackTurn : 0;
    count += unit.m_Status.m_DefencePower > 0 ? unit.m_Status.m_DefenceTurn : 0;
    count -= unit.m_Status.m_DefencePower < 0 ? unit.m_Status.m_DefenceTurn : 0;
    count += unit.m_Status.m_QuickTurn;
    count += unit.m_Status.m_SlowTurn;
    count += unit.m_Status.m_Charge;
    count += unit.m_Status.m_AllergyTurn;
    count += unit.m_Status.m_OverTurnCount;
    count += unit.m_Status.m_TransTurn;
    count += unit.m_Status.m_CounterTurn;
    count += unit.m_Status.m_BombCounterTurn;
    count += unit.m_Status.m_RegenerationHpTurn;
    count += unit.m_Status.m_RegenerationFpTurn;
    count += unit.m_Status.m_KoTurn;
    return count != 0;
}

/** Does nothing; seqTurn calls it where a unit thaws (BTLSEQ_TURN_FREEZE). */
// FAKE: the empty call keeps the compiler from merging the end of that code with the `continue`s before it.
inline void KeepBlock() {}

/**
 * Mario's recovery of his disabled commands: the event, then the sound and the vibration, each
 * looking Mario up again.
 */
__attribute__((always_inline)) inline void RunMarioCommandRecovery() {
    RunRecoveryEventInt(g_BattleWork->getMario(), "status_recovery", "subsetevt_status_recovery", -1);
    g_BattleWork->getMario()->getBodyParts()->playSe("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    g_BattleWork->getMario()->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
}

/** The partner's recovery of its disabled commands. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void RunPartyCommandRecovery() {
    RunRecoveryEventInt(g_BattleWork->getParty(), "status_recovery", "subsetevt_status_recovery", -1);
    g_BattleWork->getParty()->getBodyParts()->playSe("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    g_BattleWork->getParty()->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
}

#if TTYD_VERSION >= 101
/** The id of the battle's group (1.0.1 compares it with the tutorial lectures). */
inline const char* BattleGroupId() {
    return g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_Id;
}
#endif

}  // namespace

/**
 * A turn: the damage and the recoveries that come before the moves, the statuses' count-down, then the phases
 * (BTLSEQ_TURN_*; GameCube TTYD's btlseqTurn). 1.0.1 skips the Happy Heart and Happy Flower badges in the
 * tutorial battles.
 */
// FAKE: each skip of the lectures is written out, and unit_fix_data.h and scene_obj.h are included, only to
// make the compiler choose as in the original.
void CommandWork::seqTurn() {
    // Whether a unit had something to show in this step, and whether one recovered.
    bool any;
    bool recovered;
    for (;;) {
        switch (BattleGetSeq(g_BattleWork, SEQ_TURN)) {
        case BTLSEQ_TURN_POISON_DAMAGE_WAIT:
        case BTLSEQ_TURN_REGENERATION_HP_WAIT:
        case BTLSEQ_TURN_REGENERATION_FP_WAIT:
        case BTLSEQ_TURN_HAPPY_HEART_WAIT:
        case BTLSEQ_TURN_HAPPY_FLOWER_WAIT:
        case BTLSEQ_TURN_SLEEP_WAIT:
        case BTLSEQ_TURN_STAN_WAIT:
        case BTLSEQ_TURN_GURUGURU_WAIT:
        case BTLSEQ_TURN_CONFUSION_WAIT:
        case BTLSEQ_TURN_BIRIBIRI_WAIT:
        case BTLSEQ_TURN_DODGE_WAIT:
        case BTLSEQ_TURN_FIRE_WAIT:
        case BTLSEQ_TURN_FREEZE_WAIT:
        case BTLSEQ_TURN_BIG_WAIT:
        case BTLSEQ_TURN_SMALL_WAIT:
        case BTLSEQ_TURN_POISON_WAIT:
        case BTLSEQ_TURN_TUYOTUYO_WAIT:
        case BTLSEQ_TURN_YOWAYOWA_WAIT:
        case BTLSEQ_TURN_HARD_WAIT:
        case BTLSEQ_TURN_SOFT_WAIT:
        case BTLSEQ_TURN_ALLERGY_WAIT:
        case BTLSEQ_TURN_REGENERATION_HP_TURN_WAIT:
        case BTLSEQ_TURN_REGENERATION_FP_TURN_WAIT:
        case BTLSEQ_TURN_TRANS_WAIT:
        case BTLSEQ_TURN_QUICK_WAIT:
        case BTLSEQ_TURN_SLOW_WAIT:
        case BTLSEQ_TURN_COUNTER_WAIT:
        case BTLSEQ_TURN_BOMB_COUNTER_WAIT:
        case BTLSEQ_TURN_MARIO_JUMP_WAIT:
        case BTLSEQ_TURN_MARIO_HAMMER_WAIT:
        case BTLSEQ_TURN_MARIO_ITEM_WAIT:
        case BTLSEQ_TURN_PARTY_SKILL_WAIT:
        case BTLSEQ_TURN_PARTY_ITEM_WAIT:
        case BTLSEQ_TURN_MAJINAI_POWER_UP_WAIT:
        case BTLSEQ_TURN_MAJINAI_DEFENCE_UP_WAIT:
            // A *_WAIT step: the events of the step before it end, then the next one starts.
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            if (checkConcluded(false)) {
                BattleSetSeq(g_BattleWork, SEQ_STAGE, BATTLE_STAGE_END);
                BattleSetSeq(g_BattleWork, SEQ_END, BTLSEQ_END_START);
                return;
            }
            g_BattleWork->consumeReserveItems();
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        case BTLSEQ_TURN_START:
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_FIRST_PROCESS);
        case BTLSEQ_TURN_FIRST_PROCESS:
            startTurn();
            s_WaitTime = 0.0f;
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        case BTLSEQ_TURN_STEP_2:
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_RULE_DISP);
            continue;
        case BTLSEQ_TURN_RULE_DISP:
            if (g_BattleWork->m_Turn != 1) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_STATUS_DISP);
                continue;
            }
            if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
                // The Glitz Pit shows the match's rule first.
                g_BattleWork->m_SeqWaitTimer = data::GetParamData("SYS_MSG_RULE_DISP_FRAME", 0)->m_Value;
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                seqTurn();
                FieldBattleInfo* info = g_BattleWork->m_FieldBattleInfo;
                ui::Manager* manager = g_BattleWork->m_UIManager;
                const char* message;
                // FAKE: CompareNo works on the global pouch and never reads its object; the original passes
                // no object at all (x0 is left as it is), which an object that is never set gives.
                const pouch::GswEvent* event;
                if (event->CompareNo(as::string("STG3_34").c_str()) == -1) {
                    if (pouch::g_Switch->getGsw("GSW_TOU_MARIO_RANK") <= 10) {
                        message = s_ArenaRuleMessagesLow[static_cast<u32>(info->m_ArenaMatch)];
                    } else {
                        message = s_ArenaRuleMessagesHigh[static_cast<u32>(info->m_ArenaMatch)];
                    }
                } else {
                    message = s_ArenaRuleMessagesChampion[static_cast<u32>(info->m_ArenaMatch)];
                }
                if (message == nullptr) {
                    return;
                }
                s32 param = static_cast<s32>(info->m_RuleParam);
                ui::Manager::Work& uiWork = manager->m_Works[8];
                uiWork.m_Id = 0;
                for (s32 i = 0; i < 4; i++) {
                    uiWork.m_Values[i].m_Type = unit::UNITWORK_INT;
                    uiWork.m_Values[i].m_Value = 0;
                }
                memset(uiWork.m_Text, 0, sizeof(uiWork.m_Text) + sizeof(f32) * 3);
                uiWork.m_Place.m_Window = 8;
                f32 frames = g_BattleWork->m_SeqWaitTimer;
                uiWork.m_Values[0].m_Type = unit::UNITWORK_INT;
                uiWork.m_Values[0].m_Value = param;
                uiWork.m_Frames = frames;
                ui::SetAnnounceText(uiWork, message);
                g_BattleWork->m_UIManager->getUI<ui::UIArena>()->start();
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_STATUS_DISP);
            continue;
        case BTLSEQ_TURN_RULE_DISP_WAIT:
            // The rule message counts down; A or B skips it.
            if (g_BattleWork->m_SeqWaitTimer != 0.0f) {
                g_BattleWork->m_SeqWaitTimer -= pouch::g_PouchData->fieldTimeStep;
            }
            if (g_BattleWork->m_SeqWaitTimer <= 0.0f || (g_BtlPads[0].m_Trigger[0] & (BTLPAD_A | BTLPAD_B))) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_STATUS_DISP);
            }
            return;
        case BTLSEQ_TURN_STATUS_DISP:
            // The status display waits 20 frames when a unit has a status to show.
            g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
            m_ActWaitTime = 0.0f;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (HasStatus(*unit)) {
                    m_ActWaitTime = 20.0f;
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        case BTLSEQ_TURN_STATUS_DISP_WAIT:
            if (m_ActWaitTime > 0.0f) {
                m_ActWaitTime -= pouch::g_PouchData->fieldTimeStep;
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_STEP_7);
            continue;
        case BTLSEQ_TURN_STEP_7:
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_POISON_DAMAGE);
            continue;
        case BTLSEQ_TURN_POISON_DAMAGE: {
            // Poison: damage by its power.
            any = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_POISON, &turn, &power);
                if (power < 1 || unit->isShadowGuard()) {
                    continue;
                }
                unit->m_DamageWeaponId = "Direct";
                unit->m_DamageUnitId = unit::BTLID_SYSTEM;
                unit->m_PrevStatus = unit->m_Status;
                BattleDamageDirect(unit::BTLID_SYSTEM, unit, nullptr, power, 0, 0,
                                   BTL_CODE_FLAG_LASTATTACK | BTL_CODE_DMG_NORMAL, DAMAGE_PATTERN_STATUS, 0, 0, true, unit::BTLID_SYSTEM, 0);
                any = true;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
        case BTLSEQ_TURN_FIRE_CHECK:
            // A unit that is alive and on fire starts the burn check.
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_FIRE, &turn, &power);
                if (power > 0) {
                    g_BattleWork->m_FireCheckStep = 0;
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    goto next;
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
            continue;
        case BTLSEQ_TURN_FIRE_DAMAGE:
            // The burns of the units on fire.
            if (g_BattleWork->m_FireCheckStep == 0) {
                g_BattleWork->m_FireCheckStep = 1;
                for (u32 i = 0; i < UNIT_MAX; i++) {
                    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                    if (unit == nullptr) {
                        continue;
                    }
                    if (!IsLiving(unit)) {
                        continue;
                    }
                    s32 turn;
                    s32 power;
                    unit->getStatus(STATUS_FIRE, &turn, &power);
                    if (power >= 1) {
                        unit->m_BurnDamageFlameState = 1;
                        unit->m_BurnDamageFlameActive = 1;
                    }
                }
            } else if (g_BattleWork->m_FireCheckStep != 1) {
                if (!waitAllActiveEvtEnd(false)) {
                    return;
                }
                if (checkConcluded(false)) {
                    BattleSetSeq(g_BattleWork, SEQ_STAGE, BATTLE_STAGE_END);
                    BattleSetSeq(g_BattleWork, SEQ_END, BTLSEQ_END_START);
                    return;
                }
                g_BattleWork->consumeReserveItems();
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                return;
            }
            {
                bool done = true;
                for (s32 i = 0; i < UNIT_MAX; i++) {
                    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                    if (unit == nullptr) {
                        continue;
                    }
                    if (!IsLiving(unit)) {
                        continue;
                    }
                    s32 turn;
                    s32 power;
                    unit->getStatus(STATUS_FIRE, &turn, &power);
                    if (power < 1) {
                        continue;
                    }
                    if (BSE_TurnFirstProcessEffectMain(unit)) {
                        done = false;
                    }
                }
                if (done) {
                    g_BattleWork->m_FireCheckStep++;
                }
            }
            return;
        case BTLSEQ_TURN_REGENERATION_HP: {
            // Regeneration of HP.
            any = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_REGENERATION_HP, &turn, &power);
                if (power < 1) {
                    continue;
                }
                if (!(unit->m_Attribute & unit::UNITATTR_HPInfinity)) {
                    unit->m_HpGaugeFrom = unit->m_Hp;
                    unit->m_HpGaugeTo = unit->m_Hp;
                    unit->m_HpGaugeTimer = unit->m_HpGaugeTime;
                    unit->m_HpGaugeDelayTimer = unit->m_HpGaugeDelayTime;
                    unit->m_HpGaugeFlags |= unit::HPGAUGEFLAG_LAST_ATTACK;
                }
                as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                              "regeneration", "subsetevt_regeneration_hp", 0);
                if (handle.get() != nullptr) {
                    unit->m_AttackEventContext = handle;
                    handle->m_BattleUnitId = unit->m_Id;
                    handle.get()->m_LocalWork[0] = power;
                    s_WaitTime = 60.0f;
                }
                any = true;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
        case BTLSEQ_TURN_REGENERATION_FP: {
            // Regeneration of FP.
            any = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_REGENERATION_FP, &turn, &power);
                if (power < 1) {
                    continue;
                }
                as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                              "regeneration", "subsetevt_regeneration_fp", 0);
                if (handle.get() != nullptr) {
                    unit->m_AttackEventContext = handle;
                    handle->m_BattleUnitId = unit->m_Id;
                    handle.get()->m_LocalWork[0] = power;
                    s_WaitTime = 60.0f;
                }
                any = true;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
        case BTLSEQ_TURN_HAPPY_HEART: {
            // The Happy Heart badges: a chance per badge to recover HP, lower at full HP.
            if (g_BattleWork->m_Turn < 2) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_HAPPY_FLOWER);
                seqTurn();
                return;
            }
#if TTYD_VERSION >= 101
            // Nor in the tutorial lectures (1.0.1).
            if (std::strcmp(BattleGroupId(), "gor_02_ac_lecture") == 0 ||
                std::strcmp(BattleGroupId(), "gor_02_sac_lecture") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_HAPPY_FLOWER);
                seqTurn();
                return;
            }
            if (std::strcmp(BattleGroupId(), "hei_02_03_lec_off_1") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_HAPPY_FLOWER);
                seqTurn();
                return;
            }
#endif
            any = false;
            for (u32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 badges = unit->m_BadgeHappyHeart;
                if (badges < 1) {
                    continue;
                }
                s32 count = 0;
                for (; badges > 0; badges--) {
                    s32 rate = 33 - unit->m_Hp / unit->m_MaxHp * 3;
                    if (math::Randi(99) < rate) {
                        count++;
                    }
                }
                if (count == 0) {
                    continue;
                }
                as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                              "happy_heart", "subsetevt_happy_heart", 0);
                if (handle.get() != nullptr) {
                    unit->m_AttackEventContext = handle;
                    handle->m_BattleUnitId = unit->m_Id;
                    handle.get()->m_LocalWork[0] = count;
                    s_WaitTime = 60.0f;
                }
                any = true;
            }
            if (any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            } else {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
            }
            continue;
        }
        case BTLSEQ_TURN_HAPPY_FLOWER: {
            // The Happy Flower badges, for FP.
            if (g_BattleWork->m_Turn < 2) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_SLEEP);
                seqTurn();
                return;
            }
#if TTYD_VERSION >= 101
            // Nor in the tutorial lectures (1.0.1).
            if (std::strcmp(BattleGroupId(), "gor_02_ac_lecture") == 0 ||
                std::strcmp(BattleGroupId(), "gor_02_sac_lecture") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_SLEEP);
                seqTurn();
                return;
            }
            if (std::strcmp(BattleGroupId(), "hei_02_03_lec_off_1") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_SLEEP);
                seqTurn();
                return;
            }
#endif
            any = false;
            for (u32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (!IsLiving(unit)) {
                    continue;
                }
                s32 badges = unit->m_BadgeHappyFlower;
                if (badges < 1) {
                    continue;
                }
                s32 count = 0;
                for (; badges > 0; badges--) {
                    s32 rate = 33 - unit->m_Fp / unit->m_MaxFp * 3;
                    if (math::Randi(99) < rate) {
                        count++;
                    }
                }
                if (count == 0) {
                    continue;
                }
                as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                              "happy_flower", "subsetevt_happy_flower", 0);
                if (handle.get() != nullptr) {
                    unit->m_AttackEventContext = handle;
                    handle->m_BattleUnitId = unit->m_Id;
                    handle.get()->m_LocalWork[0] = count;
                    s_WaitTime = 60.0f;
                }
                any = true;
            }
            if (any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            } else {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
            }
            continue;
        }
        case BTLSEQ_TURN_SLEEP: {
            // Sleep.
            recovered = false;
            any = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                if (IsAlive(unit) && CountDownSleep(unit)) {
                    RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", -1);
                    any = true;
                    recovered = true;
                }
                if (recovered) {
                    PlayRecoverySe(unit);
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
#define SEQ_TURN_STATUS(state, type, value)                                                    \
    case state: {                                                                              \
        recovered = false;                                                                     \
        any = false;                                                                           \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                   \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                                 \
            if (unit == nullptr) {                                                             \
                continue;                                                                      \
            }                                                                                  \
            bool counted = false;                                                              \
            if (IsAlive(unit) && CountDownStatus(unit, type, counted)) {                       \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", value); \
                any = true;                                                                    \
                recovered = true;                                                              \
            }                                                                                  \
            if (recovered) {                                                                   \
                PlayRecoverySe(unit);                                                          \
            }                                                                                  \
        }                                                                                      \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);        \
        if (!any) {                                                                            \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);    \
        }                                                                                      \
        continue;                                                                              \
    }
#define SEQ_TURN_STATUS_TURN(state, type)                                                   \
    case state: {                                                                           \
        recovered = false;                                                                  \
        any = false;                                                                        \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                              \
            if (unit == nullptr) {                                                          \
                continue;                                                                   \
            }                                                                               \
            bool counted = false;                                                           \
            if (IsAlive(unit) && CountDownStatusTurn(unit, type, counted)) {                \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", -1); \
                any = true;                                                                 \
                recovered = true;                                                           \
            }                                                                               \
            if (recovered) {                                                                \
                PlayRecoverySe(unit);                                                       \
            }                                                                               \
        }                                                                                   \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);     \
        if (!any) {                                                                         \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1); \
        }                                                                                   \
        continue;                                                                           \
    }
            SEQ_TURN_STATUS(BTLSEQ_TURN_STAN, STATUS_STAN, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_GURUGURU, STATUS_GURUGURU, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_CONFUSION, STATUS_CONFUSION, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_BIRIBIRI, STATUS_BIRIBIRI, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_DODGE, STATUS_DODGE, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_FIRE, STATUS_FIRE, -1)
        case BTLSEQ_TURN_FREEZE: {
            // Freeze: the ice breaks for 1 damage when it ends.
            s32 i;
            any = false;
            for (i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr || !IsAlive(unit)) {
                    continue;
                }
                {
                    s32 turn;
                    s32 power;
                    unit->getStatus(STATUS_FREEZE, &turn, &power);
                    if (turn == 0) {
                        continue;
                    }
                    turn += turn < 0 ? 1 : -1;
                    power += power < 0 ? 1 : -1;
                    if (turn == 0) {
                        power = 0;
                    }
                    unit->setStatus(STATUS_FREEZE, turn, power);
                    if (turn != 0) {
                        continue;
                    }
                    if (!unit->isShadowGuard()) {
                        unit->m_DamageWeaponId = "Direct";
                        unit->m_DamageUnitId = unit::BTLID_SYSTEM;
                        unit->m_PrevStatus = unit->m_Status;
                        BattleDamageDirect(unit::BTLID_SYSTEM, unit, nullptr, 1, 0, 0,
                                           BTL_CODE_FLAG_LASTATTACK | BTL_CODE_DMG_COLD, 0, 0, 0, true,
                                           unit::BTLID_SYSTEM, 0);
                        if (unit->m_Status.m_FreezeKindId == UNITKIND_MARIO) {
                            g_BattleWork->m_MarioFireDamageCount++;
                        } else if (unit->m_Status.m_FreezeKindId == UNITKIND_PARTY) {
                            g_BattleWork->m_PartyFireDamageCount++;
                        }
                    }
                }
                KeepBlock();
                any = true;
            }
            if (any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            } else {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
            }
            continue;
        }
#define SEQ_TURN_STATUS_DIRECT(state, type, turnField, powerField, value)                        \
    case state: {                                                                                \
        recovered = false;                                                                       \
        any = false;                                                                             \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                     \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                                   \
            if (unit == nullptr) {                                                               \
                continue;                                                                        \
            }                                                                                    \
            if (IsAlive(unit) && CountDownStatusDirect(unit, type, &unit::UnitStatus::turnField, \
                                                       &unit::UnitStatus::powerField)) {         \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", value);   \
                any = true;                                                                      \
                recovered = true;                                                                \
            }                                                                                    \
            if (recovered) {                                                                     \
                PlayRecoverySe(unit);                                                            \
            }                                                                                    \
        }                                                                                        \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);          \
        if (!any) {                                                                              \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);      \
        }                                                                                        \
        continue;                                                                                \
    }
            SEQ_TURN_STATUS_DIRECT(BTLSEQ_TURN_BIG, STATUS_BIG, m_SizeTurn, m_SizePower, STATUS_BIG)
            SEQ_TURN_STATUS_DIRECT(BTLSEQ_TURN_SMALL, STATUS_SMALL, m_SizeTurn, m_SizePower, STATUS_SMALL)
            SEQ_TURN_STATUS_TURN(BTLSEQ_TURN_POISON, STATUS_POISON)
            SEQ_TURN_STATUS_DIRECT(BTLSEQ_TURN_TUYOTUYO, STATUS_TUYOTUYO, m_AttackTurn, m_AttackPower, -1)
            SEQ_TURN_STATUS_DIRECT(BTLSEQ_TURN_YOWAYOWA, STATUS_YOWAYOWA, m_AttackTurn, m_AttackPower, -1)
            SEQ_TURN_STATUS_TURN(BTLSEQ_TURN_HARD, STATUS_HARD)
            SEQ_TURN_STATUS_TURN(BTLSEQ_TURN_SOFT, STATUS_SOFT)
            SEQ_TURN_STATUS(BTLSEQ_TURN_ALLERGY, STATUS_ALLERGY, -1)
            SEQ_TURN_STATUS_TURN(BTLSEQ_TURN_REGENERATION_HP_TURN, STATUS_REGENERATION_HP)
            SEQ_TURN_STATUS_TURN(BTLSEQ_TURN_REGENERATION_FP_TURN, STATUS_REGENERATION_FP)
            SEQ_TURN_STATUS(BTLSEQ_TURN_TRANS, STATUS_TRANS, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_QUICK, STATUS_QUICK, -1)
        case BTLSEQ_TURN_SLOW: {
            // Slow: the moves are worked out again when it ends.
            recovered = false;
            any = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                bool counted = false;
                if (IsAlive(unit) && CountDownStatus(unit, STATUS_SLOW, counted)) {
                    unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                    unit->m_MoveCount = unit->m_MaxMoveCount;
                    if (unit->m_Status.m_QuickTurn != 0) {
                        unit->m_MoveCount = unit->m_MaxMoveCount << 1;
                    }
                    if (unit->m_Status.m_SlowTurn != 0) {
                        if (unit->m_MoveCount > 1) {
                            unit->m_MoveCount = static_cast<u32>(unit->m_MoveCount) >> 1;
                        } else {
                            s32 wait = unit->m_MaxMoveCount < 1 ? 4 : 2;
                            if (unit->m_SlowWaitTurn >= wait) {
                                unit->m_MoveCount = 1;
                                unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                            } else {
                                unit->m_MoveCount = 0;
                                unit->m_MultiItemState = UNIT_MOVE_STATE_DONE;
                            }
                        }
                    }
                    unit->m_ThisTurnMaxMoveCount = unit->m_MoveCount;
                    if (unit->m_MoveCount == 0) {
                        unit->m_MoveCount = 0;
                        unit->m_MultiItemState = UNIT_MOVE_STATE_DONE;
                    }
                    RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", -1);
                    any = true;
                    recovered = true;
                } else {
                    // FAKE: keeps the compiler from testing `recovered` twice, once for each way the
                    // count-down fails.
                    FAKE_BARRIER();
                }
                if (recovered) {
                    PlayRecoverySe(unit);
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
            SEQ_TURN_STATUS(BTLSEQ_TURN_COUNTER, STATUS_COUNTER, -1)
            SEQ_TURN_STATUS(BTLSEQ_TURN_BOMB_COUNTER, STATUS_BOMB_COUNTER, STATUS_BOMB_COUNTER)
#undef SEQ_TURN_STATUS
#undef SEQ_TURN_STATUS_TURN
#undef SEQ_TURN_STATUS_DIRECT
        case BTLSEQ_TURN_MARIO_JUMP:
            // Mario's disabled jumps, hammers and items.
            {
                if (g_BattleWork->m_MarioJumpDisableTurn > 0) {
                    g_BattleWork->m_MarioJumpDisableTurn--;
                    if (g_BattleWork->m_MarioJumpDisableTurn == 0) {
                        RunMarioCommandRecovery();
                        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                        continue;
                    }
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_MARIO_HAMMER);
            continue;
        case BTLSEQ_TURN_MARIO_HAMMER: {
            if (g_BattleWork->m_MarioHammerDisableTurn > 0) {
                g_BattleWork->m_MarioHammerDisableTurn--;
                if (g_BattleWork->m_MarioHammerDisableTurn == 0) {
                    RunMarioCommandRecovery();
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    continue;
                }
            }
        }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_MARIO_ITEM);
            continue;
        case BTLSEQ_TURN_MARIO_ITEM: {
            if (g_BattleWork->m_MarioItemDisableTurn > 0) {
                g_BattleWork->m_MarioItemDisableTurn--;
                if (g_BattleWork->m_MarioItemDisableTurn == 0) {
                    RunMarioCommandRecovery();
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    continue;
                }
            }
        }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_PARTY_SKILL);
            continue;
        case BTLSEQ_TURN_PARTY_SKILL: {
            // The partner's disabled skills.
            bool found = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn != 0 || unit->m_Hp < 1 || unit->m_SkillDisableTurn == 0) {
                    continue;
                }
                if (--unit->m_SkillDisableTurn == 0) {
                    if (g_BattleWork->getParty() == unit) {
                        found = true;
                    }
                }
            }
            if (!found) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
                continue;
            }
            RunPartyCommandRecovery();
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        }
        case BTLSEQ_TURN_PARTY_ITEM: {
            // The partner's disabled items.
            bool found = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn != 0 || unit->m_Hp < 1 || unit->m_ItemDisableTurn == 0) {
                    continue;
                }
                if (--unit->m_ItemDisableTurn == 0) {
                    if (g_BattleWork->getParty() == unit) {
                        found = true;
                    }
                }
            }
            if (!found) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
                continue;
            }
            RunPartyCommandRecovery();
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        }
        case BTLSEQ_TURN_MAJINAI_POWER_UP:
            // The end of a charm's power-up, then of its defence-up.
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) &&
                g_BattleWork->m_MajinaiDone == MAJINAI_POWER_UP) {
                g_BattleWork->m_MajinaiDone = 0;
                RunMarioCommandRecovery();
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_MAJINAI_DEFENCE_UP);
            continue;
        case BTLSEQ_TURN_MAJINAI_DEFENCE_UP:
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) &&
                g_BattleWork->m_MajinaiDone == MAJINAI_DEFENCE_UP) {
                g_BattleWork->m_MajinaiDone = 0;
                RunMarioCommandRecovery();
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_RECOVERY_WAIT);
            continue;
        case BTLSEQ_TURN_RECOVERY_WAIT:
            if (s_WaitTime > 0.0f) {
                s_WaitTime -= pouch::g_PouchData->fieldTimeStep;
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_PHASE_START);
            continue;
        case BTLSEQ_TURN_PHASE_START:
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_PHASE);
            BattleSetSeq(g_BattleWork, SEQ_PHASE, seq::BTLSEQ_PHASE_INIT);
            continue;
        case BTLSEQ_TURN_PHASE:
            seqPhase();
            return;
        case BTLSEQ_TURN_NOZZLE_RETURN:
            // The black Shy Guys at the stage's nozzles go back.
            if (g_BattleWork->m_StageWork->m_NozzleTurnStarted || g_BattleWork->m_StageWork->m_NozzleWorkStarted) {
                g_BattleWork->m_Audience->runMemberEvent(200, true, "black_heiho_player",
                                                         "btl_audience_kinopio_nozzle_return");
                s_NozzlePlayerEvent = g_BattleWork->m_Audience->runMemberEvent(
                    201, true, "black_heiho_player", "btl_audience_kinopio_nozzle_return");
                g_BattleWork->m_Audience->runMemberEvent(202, true, "black_heiho_enemy",
                                                         "btl_audience_kinopio_nozzle_return");
                s_NozzleEnemyEvent = g_BattleWork->m_Audience->runMemberEvent(
                    203, true, "black_heiho_enemy", "btl_audience_kinopio_nozzle_return");
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
        case BTLSEQ_TURN_NOZZLE_RETURN_WAIT: {
            BattleWork* current = g_BattleWork;
            if (current->m_StageWork->m_NozzleTurnStarted || current->m_StageWork->m_NozzleWorkStarted) {
                as::Context* context = s_NozzlePlayerEvent.get();
                if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
                    return;
                }
                context = s_NozzleEnemyEvent.get();
                if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
                    return;
                }
            }
            current->m_SeqTurn++;
        }
        case BTLSEQ_TURN_END:
            g_BattleWork->m_Audience->requestTurnEvents();
            BattleSetSeq(g_BattleWork, SEQ_TURN, BTLSEQ_TURN_FIRST_PROCESS);
            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_TURN_RESET;
            return;
        default:
            return;
        }
    next:;
    }
}

/** Makes `context` the attack event of `unit`, when it could be started. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) bool KeepAttackEvent(BTLUNIT* unit, const as::ContextHandle& context) {
    if (context.get() == nullptr) {
        return false;
    }
    context->m_BattleUnitId = unit->m_Id;
    unit->m_AttackEventContext = context;
    return true;
}

/** Stops the event of `handle`, passed on as a copy. */
// FAKE: the callers pass an empty handle by value only so that each call has a copy of its own.
static inline void KillEventCopy(as::ContextHandle event, const as::ContextHandle& handle) {
    event = handle;
    unit::KillEvent(event);
}

/** The turns left of the status `status` of `unit`. */
static inline s32 StatusTurn(BTLUNIT* unit, s32 status) {
    s32 turn, power;
    unit->getStatus(status, &turn, &power);
    return turn;
}

/** Clears the action command's guard record (as the GuardOn and GuardOff natives do). */
static inline void ResetGuardInput(ACWork* ac) {
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
}

/** How many monsters are still in the battle: alive and taking part. */
static inline s32 CountLiveMonsters() {
    s32 num = 0;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
            continue;
        }
        s32 turn, power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn == 0 && unit->m_Hp > 0 &&
            !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
            num++;
        }
    }
    return num;
}

/** Whether a status keeps the unit from taking commands: asleep, stunned, frozen or down. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) bool IsStatusStopped(BTLUNIT* unit) {
    s32 turn, power;
    unit->getStatus(STATUS_SLEEP, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_STAN, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_FREEZE, &turn, &power);
    if (turn != 0) {
        return true;
    }
    unit->getStatus(STATUS_DEAD, &turn, &power);
    return turn != 0;
}

/** Whether the unit kind is Vivian's. */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) static bool IsVivian(const std::string& kind) {
    return kind == "UNITKIND_PARTY_VIVIAN";
}

// FAKE: inline, though the original calls it: that keeps the unused `this` in the calls.
inline bool CommandWork::isPhaseEnd(bool kindOneOnly) {
    s32 i = 0;
    if (kindOneOnly) {
        for (; i < UNIT_MAX; i++) {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_UnitOrder[i]);
            if (unit == nullptr || unit->m_KindId != UNITKIND_ENEMY) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0 || unit->m_MultiItemState == UNIT_MOVE_STATE_DONE || unit->m_MoveCount <= 0) {
                continue;
            }
            break;
        }
    } else {
        for (; i < UNIT_MAX; i++) {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_UnitOrder[i]);
            if (unit == nullptr) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0 || unit->m_MultiItemState == UNIT_MOVE_STATE_DONE || unit->m_MoveCount <= 0) {
                continue;
            }
            break;
        }
    }
    return i >= UNIT_MAX;
}

void CommandWork::seqPhase() {
    BattleWork* wp = g_BattleWork;
    switch (wp->m_Phase) {
    case seq::BTLSEQ_PHASE_INIT:
        wp->m_Phase = seq::BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE;
        wp->m_SeqMove = BTLSEQ_MOVE_START;
        break;
    // Each phase runs its moves (a call of its own per case).
    case seq::BTLSEQ_PHASE_MAPOBJ_PLAYER_BEFORE:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_PLAYER:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MONSTER:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_MAPOBJ:
        seqMove();
        break;
    case seq::BTLSEQ_PHASE_END:
        wp->m_SeqTurn++;
        wp->m_Phase = seq::BTLSEQ_PHASE_INIT;
        break;
    }
}

/**
 * The moves of a phase (BTLSEQ_MOVE_*): the units' events at the start of the phase, then one act after
 * another until no unit of the phase has a move left, then the audience's reaction (GameCube TTYD's
 * btlseqMove).
 */
void CommandWork::seqMove() {
    for (;;) {
        switch (BattleGetSeq(g_BattleWork, SEQ_MOVE)) {
        case BTLSEQ_MOVE_START:
            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_REACTION_POSE_START;
            if (BattleGetSeq(g_BattleWork, SEQ_PHASE) == seq::BTLSEQ_PHASE_MAPOBJ_MONSTER_BEFORE) {
                ::ui::hud::StatusHpDefault();
                AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
                sound->m_Noize = false;
                sound->m_NoizeCount = 0;
                if (sound->m_NoizeVoice.isValid()) {
                    snd::se::SetVolumeEx(sound->m_NoizeVoice, 0.0f, static_cast<f32>(g_AudienceNoizeFadeTime));
                }
                StopCrisisVoices();
            }
            phaseFirstProcess();
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        case BTLSEQ_MOVE_STEP_1:
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_MAJINAI_DEFENCE_UP);
            continue;
        case BTLSEQ_MOVE_MAJINAI_DEFENCE_UP: {
            pouch::PouchData* pouch = pouch::g_PouchData;
            BTLUNIT* mario = BattleGetMarioPtr(g_BattleWork);
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_UNISON_PHASE_EVENT);
                continue;
            }
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) {
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_UNISON_PHASE_EVENT);
                continue;
            }
            if (pouch->majinaiEffect != MAJINAI_DEFENCE_UP) {
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_UNISON_PHASE_EVENT);
                continue;
            }
            if (BattleGetSeq(g_BattleWork, SEQ_PHASE) != seq::BTLSEQ_PHASE_MONSTER) {
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_UNISON_PHASE_EVENT);
                continue;
            }
            as::ContextHandle context =
                unit::RunUnitEvent(mario->m_ScriptRes, mario->m_UnitData->m_ScriptName, mario->m_Id, "MajinaiDefenceUp",
                                   "marioAttackEvent_MajinaiDefenceUp", 0);
            context->m_BattleUnitId = mario->m_Id;
            mario->m_AttackEventContext = context;
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        }
        case BTLSEQ_MOVE_MAJINAI_DEFENCE_UP_WAIT:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        case BTLSEQ_MOVE_UNISON_PHASE_EVENT:
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit != nullptr && unit->m_UnisonPhaseEvent.m_Func.getInt() != 0) {
                    unit->startPhaseEvent(true);
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        // FAKE: the same as BTLSEQ_MOVE_MAJINAI_DEFENCE_UP_WAIT, written out again so that the two stay
        // apart.
        case BTLSEQ_MOVE_UNISON_PHASE_EVENT_WAIT:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        case BTLSEQ_MOVE_PHASE_EVENT: {
            s32 i;
            for (i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_PhaseMoveTable[i].m_UnitId);
                if (unit != nullptr && unit->m_PhaseEvent.m_Func.getInt() != 0) {
                    unit->startPhaseEvent(false);
                    g_BattleWork->m_PhaseMoveTable[i].m_UnitId = -1;
                    break;
                }
            }
            if (i < UNIT_MAX) {
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_PHASE_END_CHECK);
            continue;
        }
        case BTLSEQ_MOVE_PHASE_EVENT_WAIT:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            if (checkConcluded(false)) {
                BattleSetSeq(g_BattleWork, SEQ_STAGE, BATTLE_STAGE_END);
                BattleSetSeq(g_BattleWork, SEQ_END, BTLSEQ_END_START);
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_PHASE_EVENT);
            continue;
        case BTLSEQ_MOVE_SELECT_UNIT: {
            AudienceApInfoReport& report = g_BattleWork->m_Audience->m_ApInfoReport;
            report.m_Weapon = nullptr;
            report.m_AcSuccessRate = 0.0f;
            report.m_AcrobatRate = 0.0f;
            report.m_AcSuccessBonus = 0.0f;
            report.m_AcrobatBonus = 0.0f;
            report.m_AcSuccessWork = 0;
            report.m_BingoRate = 0;
            report.m_Count = 0;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit != nullptr) {
                    unit->m_Token &= UNITTOKEN_KEEP_MASK;
                    unit->m_AttackHitCount = 0;
                    unit->m_LastAttackHitCount = 0;
                    unit->m_HpDamageCount = 0;
                    unit->m_TotalHpDamage = 0;
                    unit->m_TotalFpDamage = 0;
                    unit->m_TotalFpRealDamage = 0;
                    unit->m_HpDamage = 0;
                    unit->m_FpDamage = 0;
                    unit->m_FpRealDamage = 0;
                }
            }
            // The first unit in the order that can still act; a unit that changed its
            // position (UNIT_MOVE_STATE_POSITION_CHANGE) only loses that state.
            s32 id = -1;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BattleWork* wp = g_BattleWork;
                id = wp->m_UnitOrder[i];
                if (id == -1) {
                    continue;
                }
                // FAKE: keeps `wp` in a variable of its own in every pass.
                FAKE_USE_VOLATILE(wp);
                BTLUNIT* unit = BattleGetUnitPtr(wp, id);
                if (unit == nullptr || unit->m_MoveCount <= 0) {
                    continue;
                }
                s32 state = unit->m_MultiItemState;
                if (state == UNIT_MOVE_STATE_DONE) {
                    continue;
                }
                if (!IsUnitDead(unit) || (unit->m_Attribute & unit::UNITATTR_Undead)) {
                    if (state != UNIT_MOVE_STATE_POSITION_CHANGE) {
                        break;
                    }
                    unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                }
            }
            g_BattleWork->m_AttackUnitId = id;
            BattleGetUnitPtr(g_BattleWork, id)->m_Token |= unit::UNITTOKEN_ACT;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                s32 order = g_BattleWork->m_UnitOrder[i];
                if (order == -1) {
                    continue;
                }
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, order);
                if (unit != nullptr && unit->m_MultiItemState == UNIT_MOVE_STATE_POSITION_CHANGE) {
                    unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                }
            }
            if (BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId)->m_KindId == UNITKIND_MARIO) {
                // Without a jump (hammer) badge or better boots (hammer), the jump (hammer)
                // command needs no list; with the badge switch, when it offers one weapon.
                pouch::PouchData* pouch = pouch::g_PouchData;
                std::string badge;
                g_BattleWork->m_BattleFlags |= BATTLEFLAG_COMMAND_SHORTCUT_JUMP | BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                    if (makeSelectWeaponTable(seq::ACTCLASS_JUMP) > 1) {
                        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                    }
                } else {
                    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                        badge = pouch->equipBadges[i];
                        const fld::item::ItemData* item = fld::data::GetItemData(badge.c_str());
                        if (item->kind == fld::item::ITEM_KIND_BADGE_JUMP) {
                            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                            break;
                        }
                    }
                    if (pouch->bootsLv > 1) {
                        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_JUMP;
                    }
                }
                if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                    if (makeSelectWeaponTable(seq::ACTCLASS_HAMMER) > 1) {
                        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                    }
                } else {
                    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_HAMMER)) {
                        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                            badge = pouch->equipBadges[i];
                            const fld::item::ItemData* item = fld::data::GetItemData(badge.c_str());
                            if (item->kind == fld::item::ITEM_KIND_BADGE_HAMMER) {
                                g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                                break;
                            }
                        }
                        if (pouch->hammerLv > 1) {
                            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND_SHORTCUT_HAMMER;
                        }
                    }
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_START);
            return;
        }
        case BTLSEQ_MOVE_ACT:
            seqAct();
            return;
        case BTLSEQ_MOVE_PHASE_END_CHECK: {
            if (checkConcluded(false)) {
                BattleSetSeq(g_BattleWork, SEQ_STAGE, BATTLE_STAGE_END);
                BattleSetSeq(g_BattleWork, SEQ_END, BTLSEQ_END_START);
                return;
            }
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = g_BattleWork->m_Units[i];
                if (unit != nullptr) {
                    unit->m_TotalHpDamage = 0;
                    unit->m_Token &= ~unit::UNITTOKEN_ACT;
                }
            }
            g_BattleWork->m_StatusChangeMsgMask = 0;
            bool end = isPhaseEnd(false);
            if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) || end) {
                g_BattleWork->m_Audience->changePhase(BattleGetSeq(g_BattleWork, SEQ_PHASE));
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_SELECT_UNIT);
            continue;
        }
        case BTLSEQ_MOVE_AUDIENCE_REACTION: {
            if (g_BattleWork->m_Audience->checkReactionPerPhase()) {
                return;
            }
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            RunPuniEscapeEvent(g_BattleWork->m_Audience);
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            continue;
        }
        case BTLSEQ_MOVE_AUDIENCE_WAIT: {
            AudienceWork* audience = g_BattleWork->m_Audience;
            if (unit::IsEventRunning(audience->m_Event)) {
                return;
            }
            audience->m_Event = as::ContextHandle();
            BattleStatusChangeMsgAdjust();
            if (BattleStatusChangeMsgMain()) {
                return;
            }
            if (CountElementAPStars(*ui::DynamicCast<ui::UIElementAP>(
                    g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_ELEMENT_AP].get())) != 0) {
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
            return;
        }
        case BTLSEQ_MOVE_END:
            if (CountElementAPStars(*ui::DynamicCast<ui::UIElementAP>(
                    g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_ELEMENT_AP].get())) == 0) {
                BattleSetSeq(g_BattleWork, SEQ_PHASE, BattleGetSeq(g_BattleWork, SEQ_PHASE) + 1);
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_START);
            }
            return;
        case BTLSEQ_MOVE_END_2_START:
            BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_END_2);
            // fall through
        case BTLSEQ_MOVE_END_2:
            if (CountElementAPStars(*ui::DynamicCast<ui::UIElementAP>(
                    g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_ELEMENT_AP].get())) == 0) {
                BattleSetSeq(g_BattleWork, SEQ_PHASE, BattleGetSeq(g_BattleWork, SEQ_PHASE) + 1);
                BattleSetSeq(g_BattleWork, SEQ_MOVE, BTLSEQ_MOVE_START);
            }
            return;
        default:
            return;
        }
    }
}

/**
 * One act of the unit whose turn it is (BTLSEQ_ACT_*): the player's choice of a command, or the unit's own,
 * then the attack event, the messages of the statuses it changed and the audience's reaction (GameCube TTYD's
 * btlseqAct).
 */
void CommandWork::seqAct() {
    // The countdown of the battle ran out.
    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_TIME_UP) &&
        (pouch::g_PouchData->countDown.flags & (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) ==
            (pouch::COUNTDOWN_RUNNING | pouch::COUNTDOWN_ENDED)) {
        BattleSetSeq(g_BattleWork, SEQ_STAGE, BATTLE_STAGE_END);
        BattleSetSeq(g_BattleWork, SEQ_END, BTLSEQ_END_TIME_UP);
        return;
    }
    switch (BattleGetSeq(g_BattleWork, SEQ_ACT)) {
    case BTLSEQ_ACT_START: {
        if (g_BattleWork->m_UIManager->m_EntryStep != -1) {
            return;
        }
        g_BattleWork->m_BattleFlags =
            (g_BattleWork->m_BattleFlags & ~(BATTLEFLAG_FIGHTING_POSE_END | BATTLEFLAG_REACTION_POSE_START)) |
            BATTLEFLAG_FIGHTING_POSE_END;
        g_BattleWork->m_BattleFlags2 &= ~BATTLEFLAG2_ACT_END;
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        g_BattleWork->m_Audience->refreshVoiceLoops();
        unit->m_SuitoruPoint = 0;
        unit->m_CounteredEvent = 0;
        AudienceWork* audience = g_BattleWork->m_Audience;
        audience->m_BaseFlags &= ~AUDIENCE_BASE_FLAG_ACT_MASK;
        audience->m_ActReactionNum = 0;
        g_BattleWork->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(g_BattleWork->m_AC);
        bool stopped = true;
        if (unit->m_KindId == UNITKIND_MARIO) {
            stopped = IsStatusStopped(unit);
        } else if (unit->m_KindId == UNITKIND_PARTY) {
            stopped = IsStatusStopped(unit);
        }
        if (stopped) {
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_NO_COMMAND);
            return;
        }
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) && unit->m_Position.get_x() < -120.0f) {
            unit->m_MoveCount = 0;
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_PER_ACT);
            return;
        }
        if (unit->m_KindId == UNITKIND_MARIO && (unit->m_Attribute & unit::UNITATTR_Hide)) {
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_HIDE_EVENT);
            return;
        }
        if (IsVivian(unit->m_Kind) && (BattleGetMarioPtr(g_BattleWork)->m_Attribute & unit::UNITATTR_Hide)) {
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_HIDE_EVENT);
            return;
        }
        if (unit->m_Status.m_OverTurnCount > 0) {
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_WAKEUP_EVENT);
            return;
        }
        startCommandInput();
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_CAMERA_WAIT);
        return;
    }
    case BTLSEQ_ACT_CAMERA_WAIT:
        // Wait for the camera to settle.
        {
            const math::Vec3& speed = g_BattleWork->m_Camera->m_MoveSpeed;
            f32 x = speed.get_x();
            f32 y = speed.get_y();
            f32 z = speed.get_z();
            if (std::sqrt(x * x + y * y + z * z) > 0.2f) {
                return;
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_COMMAND_INPUT);
        // fall through
    case BTLSEQ_ACT_COMMAND_INPUT:
        if (commandInput()) {
            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND;
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_LOAD_SUB_SCRIPT);
        }
        return;
    case BTLSEQ_ACT_NO_COMMAND: {
        // A unit that cannot be commanded: its own act.
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS;
        s32 turn, power;
        unit->getStatus(STATUS_FREEZE, &turn, &power);
        if (turn == 0) {
            unit->getStatus(STATUS_STAN, &turn, &power);
            if (turn == 0) {
                unit->getStatus(STATUS_SLEEP, &turn, &power);
                if (turn == 0 && !(unit->m_StatusFlags & unit::STATUSFLAG_TURN)) {
                    unit->m_UnitFlags |= unit::UNITFLAG_Act_ItemNoDisp;
                }
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
        return;
    }
    case BTLSEQ_ACT_HIDE_EVENT: {
        // Mario hides with Vivian: they come out of the shadows, by the event of the unit's data.
        BTLUNIT* mario = BattleGetMarioPtr(g_BattleWork);
        if (mario->m_MoveCount == 0) {
            mario->m_MoveColorLvTarget = 96.0f;
        }
        BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)];
        unit->m_AttackEvent.m_Func = unit::FindUnitData(unit, BATTLEDATAINDEX_HIDE_EVENT);
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS | ATTACK_EVENT_MODE_CERTAIN | ATTACK_EVENT_MODE_HIDE;
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
        return;
    }
    case BTLSEQ_ACT_WAKEUP_EVENT: {
        BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)];
        unit->m_AttackEvent.m_Func = unit::FindUnitData(unit, BATTLEDATAINDEX_WAKEUP_EVENT);
        unit->m_AttackEventMode = ATTACK_EVENT_MODE_KEEP_STATUS | ATTACK_EVENT_MODE_CERTAIN;
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
        return;
    }
    case BTLSEQ_ACT_LOAD_SUB_SCRIPT: {
        // An item's weapon with its own sub-script loads it first.
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        // The attack event holds the weapon's name until then.
        if (unit->m_AttackEvent.m_Func.m_Type != unit::UNITWORK_STRING) {
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
            return;
        }
        data::WEAPON* weapon = data::GetWeapon(unit->m_AttackEvent.m_Func.m_Value.str);
        if (weapon != nullptr && weapon->m_SubScriptFunc != nullptr) {
            const char* func = weapon->m_AttackEvent;
            unit->m_AttackEvent.m_Func.m_Type = unit::UNITWORK_STRING;
            unit->m_AttackEvent.m_Func.m_Value.str = func;
            unit::LoadSubScript(weapon->m_SubScript, weapon->m_SubScriptFunc);
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_LOAD_SUB_SCRIPT_WAIT);
            return;
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
        return;
    }
    case BTLSEQ_ACT_LOAD_SUB_SCRIPT_WAIT:
        if (unit::g_SubScript.get() != nullptr && !unit::g_SubScript.get()->isLoaded()) {
            return;
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_ATTACK);
        return;
    case BTLSEQ_ACT_ATTACK: {
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        ui::UIAC* ac = g_BattleWork->m_UIManager->getUI<ui::UIAC>();
        ac->m_AddAudience = true;
        ResetGuardInput(g_BattleWork->m_AC);
        if (unit->m_KindId == UNITKIND_ENEMY) {
            g_BattleWork->m_BattleFlags |= BATTLE_FLAG_GUARD;
            ResetGuardInput(g_BattleWork->m_AC);
        }
        if (!(unit->m_AttackEventMode & ATTACK_EVENT_MODE_KEEP_STATUS)) {
            g_BattleWork->m_StatusWindowSystem = false;
            g_BattleWork->updateStatusWindow();
        }
        if (unit->m_AttackEventMode & ATTACK_EVENT_MODE_HIDE) {
            if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                as::ContextHandle context =
                    unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attack",
                                       unit->m_AttackEvent.m_Func.m_Value.str, 0);
                if (KeepAttackEvent(unit, context)) {
                    unit->m_AttackCount++;
                }
            }
        } else if (unit->m_AttackEventMode & ATTACK_EVENT_MODE_CERTAIN) {
            if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                as::ContextHandle context =
                    unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attack",
                                       unit->m_AttackEvent.m_Func.m_Value.str, 0);
                if (KeepAttackEvent(unit, context)) {
                    unit->m_AttackCount++;
                }
            }
        } else {
            // A confused unit may do something else, and an electrified one nothing.
            f32 confuseRate = data::GetParamData("CONFUSE_ACT_RATE", 0)->m_Value;
            f32 biribiriRate = data::GetParamData("BIRIBIRI_NOMOVE_RATE", 0)->m_Value;
            bool stopped = StatusTurn(unit, STATUS_SLEEP) != 0 || StatusTurn(unit, STATUS_STAN) != 0 ||
                           StatusTurn(unit, STATUS_FREEZE) != 0 ||
                           (StatusTurn(unit, STATUS_DEAD) != 0 && !(unit->m_Attribute & unit::UNITATTR_Undead));
            if (!stopped) {
                if (unit->checkStatus(STATUS_BIRIBIRI) &&
                    static_cast<s32>(biribiriRate) > std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine)) {
                    as::ContextHandle context =
                        unit::RunEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, "btldefaultevt_BiribiriMove", 0);
                    KeepAttackEvent(unit, context);
                } else {
                    if (StatusTurn(unit, STATUS_CONFUSION) != 0 &&
                        static_cast<s32>(confuseRate) > std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine)) {
                        unit->m_Token |= unit::UNITTOKEN_CONFUSE_ACT;
                        unit::ReleaseSubScript();
                        if (unit->m_ConfusionEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                            as::ContextHandle context =
                                unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attack",
                                                   unit->m_ConfusionEvent.m_Func.m_Value.str, 0);
                            if (KeepAttackEvent(unit, context)) {
                                unit->m_AttackCount++;
                            }
                        }
                    } else if (unit->m_AttackEvent.m_Func.m_Type == unit::UNITWORK_STRING) {
                        as::ContextHandle context =
                            unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attack",
                                               unit->m_AttackEvent.m_Func.m_Value.str, 0);
                        if (KeepAttackEvent(unit, context)) {
                            unit->m_AttackCount++;
                        }
                    }
                }
            }
        }
        // The attack event runs: the wait event stops.
        as::Context* attack = unit->m_AttackEventContext.get();
        if (attack != nullptr && attack->m_State == as::Context::STATE_RUNNING) {
            as::Context* wait = unit->m_WaitEventContext.get();
            if (wait != nullptr && wait->m_State == as::Context::STATE_RUNNING) {
                KillEventCopy(as::ContextHandle(), unit->m_WaitEventContext);
                unit->m_WaitEventContext = as::ContextHandle();
            }
        }
        m_ActWaitTime = 4.0f;
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        return;
    }
    case BTLSEQ_ACT_ATTACK_WAIT: {
        if (m_ActWaitTime > 0.0f) {
            m_ActWaitTime -= pouch::g_PouchData->fieldTimeStep;
            if (m_ActWaitTime <= 0.0f) {
                g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_STATUS_EFFECT;
            }
        }
        if (m_ActKind == ACTKIND_PRESENT_LOOK && startAudienceAttack()) {
            // While the unit looks at a member of the audience about to throw something, X attacks the member.
            // A Double or Triple Dip under way goes on to its next item.
            g_BattleWork->m_Audience->m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_CANCEL;
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
            unit->reserved_1068 = 0;
            switch (unit->m_MultiItemState) {
            case UNIT_MOVE_STATE_TRIPLE_DIP_1:
                unit->m_MultiItemState = UNIT_MOVE_STATE_TRIPLE_DIP_2;
                break;
            case UNIT_MOVE_STATE_TRIPLE_DIP_2:
                unit->m_MultiItemState = UNIT_MOVE_STATE_TRIPLE_DIP_3;
                break;
            case UNIT_MOVE_STATE_TRIPLE_DIP_3:
                unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                break;
            case UNIT_MOVE_STATE_DOUBLE_DIP_1:
                unit->m_MultiItemState = UNIT_MOVE_STATE_DOUBLE_DIP_2;
                break;
            case UNIT_MOVE_STATE_DOUBLE_DIP_2:
                unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                break;
            }
            setAttackEvent(unit, this);
            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_COMMAND;
            BattleSetSeq(g_BattleWork, SEQ_ACT, BTLSEQ_ACT_LOAD_SUB_SCRIPT);
            return;
        }
        {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
            if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_SAC_END) ||
                (unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY))) {
                if (!waitAllActiveEvtEndEx(false, true)) {
                    return;
                }
            } else {
                if (!waitAllActiveEvtEndEx(false, false)) {
                    return;
                }
            }
        }
        if (ui::DynamicCast<ui::UIMessage>(g_BattleWork->m_UIManager->m_UIs[ui::UI_INDEX_MESSAGE].get())->isOpen()) {
            return;
        }
        {
            s32 num = 0;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                s32 turn, power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn == 0 && unit->m_Hp > 0 &&
                    !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
                    num += unit->isDispStatus();
                }
            }
            if (num > 0) {
                g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
    }
        // fall through
    case BTLSEQ_ACT_STATUS_DISP_WAIT: {
        s32 num = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
            if (unit == nullptr) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn == 0 && unit->m_Hp > 0 &&
                !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
                num += unit->isDispStatus();
            }
        }
        if (num > 0) {
            return;
        }
    }
        if (!checkConcluded(false)) {
            BattleStatusChangeMsgAdjust();
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        return;
    case BTLSEQ_ACT_MOVE_END: {
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
            return;
        }
        g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_ACT_END;
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        if (unit != nullptr) {
            unit->m_UnitFlags &= ~unit::UNITFLAG_Act_ItemNoDisp;
            if (unit->m_Token & unit::UNITTOKEN_CHARGE_USED) {
                // The charge is used up.
                unit->setStatus(STATUS_CHARGE, 1, -99);
                unit->m_Token &= ~unit::UNITTOKEN_CHARGE_USED;
                for (s32 i = 0; i < unit::UNIT_PARTS_MAX; i++) {
                    unit::UNITPARTS* parts = unit->m_PartsTable[i];
                    if (parts == nullptr || parts->m_Model.get() == nullptr) {
                        continue;
                    }
                    gfx::models::DefaultObj* obj = parts->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj();
                    if (obj != nullptr) {
                        std::map<u16, gfx::ModelComponent*>::iterator it =
                            obj->m_Components.find(gfx::ChargeComponent::KIND);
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
            }
            unit->reserved_1068 = 0;
            switch (unit->m_MultiItemState) {
            case UNIT_MOVE_STATE_NORMAL:
                break;
            case UNIT_MOVE_STATE_QUICK_CHANGE:
            case UNIT_MOVE_STATE_AUDIENCE_ACT:
            case UNIT_MOVE_STATE_MONOSIRI:
                unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                goto next;
            case UNIT_MOVE_STATE_TRIPLE_DIP_1:
                unit->m_MultiItemState = UNIT_MOVE_STATE_TRIPLE_DIP_2;
                goto next;
            case UNIT_MOVE_STATE_TRIPLE_DIP_2:
                unit->m_MultiItemState = UNIT_MOVE_STATE_TRIPLE_DIP_3;
                goto next;
            case UNIT_MOVE_STATE_TRIPLE_DIP_3:
            case UNIT_MOVE_STATE_DOUBLE_DIP_2:
                unit->m_MultiItemState = UNIT_MOVE_STATE_NORMAL;
                break;
            case UNIT_MOVE_STATE_DOUBLE_DIP_1:
                unit->m_MultiItemState = UNIT_MOVE_STATE_DOUBLE_DIP_2;
                goto next;
            default:
                goto next;
            }
            // The act is over: one move less, unless the unit hustles.
            if (unit->m_StatusFlags & unit::STATUSFLAG_HUSTLE) {
                unit->m_StatusFlags &= ~unit::STATUSFLAG_HUSTLE;
            } else if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) ||
                       (unit->m_KindId != UNITKIND_MARIO && unit->m_KindId != UNITKIND_PARTY) ||
                       (g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_NONE ||
                        g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_GUARD ||
                        g_BattleWork->m_ACMasterMode == unit::lecture::BTLLECTURE_AC_MASTER_MODE_COUNTER)) {
                unit->m_MoveCount--;
            }
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) {
                unit->m_MoveCount = 0;
            } else if (unit->m_MoveCount > 0) {
                goto next;
            }
            unit->m_MultiItemState = UNIT_MOVE_STATE_DONE;
            if (unit->m_Token & unit::UNITTOKEN_HASTLE_ACT) {
                unit->m_Token &= ~unit::UNITTOKEN_HASTLE_ACT;
            } else {
                unit->m_SlowWaitTurn = 0;
            }
            if (unit->m_Belong == unit::BTL_BELONG_PLAYER && unit->m_MovePhase == seq::BTLSEQ_PHASE_PLAYER) {
                // The party is done: Mario's color goes grey unless he or the partner is held.
                if (!isPhaseEnd(false) &&
                    !(g_BattleWork->m_BattleFlags & (BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_TURN_RESET)) &&
                    !checkConcluded(false)) {
                    BTLUNIT* mario = BattleGetMarioPtr(g_BattleWork);
                    BTLUNIT* party;
                    if (mario == nullptr || mario->canAct() || (party = GetParty()) == nullptr || party->canAct()) {
                        unit->m_MoveColorLvTarget = 96.0f;
                    }
                }
                if ((isPhaseEnd(false) || (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET)) && GetParty() != nullptr) {
                    ::ui::hud::StatusHpDefault();
                }
            }
        }
    next:
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        return;
    }
    case BTLSEQ_ACT_EVENT_WAIT: {
        BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
        // FAKE: the same wait in both arms, because the original makes the test.
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_SAC_END) ||
            (unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY))) {
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
        } else {
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
        }
    }
        {
            s32 num = 0;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
                if (unit == nullptr) {
                    continue;
                }
                s32 turn, power;
                unit->getStatus(STATUS_DEAD, &turn, &power);
                if (turn == 0 && unit->m_Hp > 0 &&
                    !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
                    num += unit->isDispStatus();
                }
            }
            if (num > 0) {
                g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        // fall through
    case BTLSEQ_ACT_STATUS_DISP_WAIT_2: {
        s32 num = 0;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);
            if (unit == nullptr) {
                continue;
            }
            s32 turn, power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn == 0 && unit->m_Hp > 0 &&
                !(unit->m_Attribute & (unit::UNITATTR_Noncombatant | unit::UNITATTR_Corpse))) {
                num += unit->isDispStatus();
            }
        }
        if (num > 0) {
            return;
        }
    }
        if (!checkConcluded(false)) {
            BattleStatusChangeMsgAdjust();
        }
        g_BattleWork->m_BattleFlags2 &= ~BATTLEFLAG2_ACT_END;
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        return;
    case BTLSEQ_ACT_STATUS_MSG:
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_STATUS_EFFECT;
            return;
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        // fall through
    case BTLSEQ_ACT_PER_ACT:
        if (!(g_BattleWork->m_BattleFlags & (BATTLEFLAG_ESCAPE | BATTLEFLAG_INTERRUPT))) {
            g_BattleWork->m_StatusWindowSystem = true;
            g_BattleWork->updateStatusWindow();
        }
        g_BattleWork->consumeReserveItems();
        g_BattleWork->m_Audience->perAct();
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        // fall through
    case BTLSEQ_ACT_AUDIENCE_WAIT: {
        AudienceWork* audience = g_BattleWork->m_Audience;
        if (unit::IsEventRunning(audience->m_Event)) {
            return;
        }
        audience->m_Event = as::ContextHandle();
        if (!checkConcluded(false) && BattleBreakSlot_CheckReaction()) {
            return;
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
    }
        // fall through
    case BTLSEQ_ACT_STATUS_MSG_2:
        if (!checkConcluded(false) && BattleStatusChangeMsgMain()) {
            return;
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
        // fall through
    case BTLSEQ_ACT_ACT_END_EVENT: {
        {
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId);
            if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_SAC_END) ||
                (unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY))) {
                if (!waitAllActiveEvtEnd(false)) {
                    return;
                }
            } else {
                if (!waitAllActiveEvtEnd(false)) {
                    return;
                }
            }
        }
        g_BattleWork->m_BattleFlags &= ~BATTLE_FLAG_GUARD;
        ResetGuardInput(g_BattleWork->m_AC);
        // The act-end events of the unit that moved and of the tutorial's teacher.
        if (BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId)) {
            unit->m_ActEndEventContext = as::ContextHandle();
            if (unit->m_ActEndEvent.m_Func.getInt() != 0) {
                as::ContextHandle context =
                    unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "actEndEvent",
                                       unit->m_ActEndEvent.m_Func.getEventFuncName(), 0);
                if (context.get() != nullptr) {
                    unit->m_ActEndEventContext = context;
                    context->m_BattleUnitId = unit->m_Id;
                    as::Context* wait = unit->m_WaitEventContext.get();
                    if (wait != nullptr && wait->m_State == as::Context::STATE_RUNNING) {
                        KillEventCopy(as::ContextHandle(), unit->m_WaitEventContext);
                    }
                }
            }
        }
        if (BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_LectureUnitId)) {
            unit->m_ActEndEventContext = as::ContextHandle();
            if (unit->m_ActEndEvent.m_Func.getInt() != 0) {
                as::ContextHandle context =
                    unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "actEndEvent",
                                       unit->m_ActEndEvent.m_Func.getEventFuncName(), 0);
                if (context.get() != nullptr) {
                    unit->m_ActEndEventContext = context;
                    context->m_BattleUnitId = unit->m_Id;
                    as::Context* wait = unit->m_WaitEventContext.get();
                    if (wait != nullptr && wait->m_State == as::Context::STATE_RUNNING) {
                        KillEventCopy(as::ContextHandle(), unit->m_WaitEventContext);
                    }
                }
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
    }
        // fall through
    case BTLSEQ_ACT_ACT_END_EVENT_WAIT: {
        if (BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId)) {
            if (unit::IsEventBusy(unit->m_ActEndEventContext)) {
                if (unit::IsRunningEvent(unit->m_ActEndEventContext)) {
                    return;
                }
                unit->m_ActEndEventContext = as::ContextHandle();
            }
        }
        if (BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_LectureUnitId)) {
            if (unit::IsEventBusy(unit->m_ActEndEventContext)) {
                if (unit::IsRunningEvent(unit->m_ActEndEventContext)) {
                    return;
                }
                unit->m_ActEndEventContext = as::ContextHandle();
            }
        }
        BattleSetSeq(g_BattleWork, SEQ_ACT, BattleGetSeq(g_BattleWork, SEQ_ACT) + 1);
    }
        // fall through
    case BTLSEQ_ACT_END: {
        s32 num = CountLiveMonsters();
        BTLUNIT* unit;
        // FAKE: the same wait in both arms, because the original makes the test.
        if (num > 1 && ((unit = BattleGetUnitPtr(g_BattleWork, g_BattleWork->m_AttackUnitId)),
                        ((g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_SAC_END) ||
                         (unit != nullptr && (unit->m_KindId == UNITKIND_MARIO ||
                                              unit->m_KindId == UNITKIND_PARTY))))) {
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
        } else {
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
        }
        g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_LECTURE_SAC_END;
        BattleSetSeq(g_BattleWork, SEQ_MOVE, BattleGetSeq(g_BattleWork, SEQ_MOVE) + 1);
        return;
    }
    }
}

}  // namespace btl
}  // namespace wld
