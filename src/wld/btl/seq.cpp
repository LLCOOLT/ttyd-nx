// The battle's sequence: the state machine of a turn (GameCube TTYD's btlseqTurn).
//
// The turn starts (startTurn), then the statuses of every unit count down one turn each, one
// status per pair of states: the even state counts down and runs the units' "status_recovery"
// events, the odd state after it waits for the events (and the end of the battle), then goes on.
// After the statuses come the badges' recoveries, the regeneration, the disabled commands and the
// audience; then the phase sequence (seqPhase) runs the turn.

#include <cstring>
#include <random>

#include "as/context.h"
#include "as/handle.h"
#include "as/string.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "version.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {

using unit::BTLUNIT;

// The unit with index `id`, or null (src/wld/btl/work.cpp).
BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id);
// The state of sequence `type` of the battle, and its setter (src/wld/btl/work.cpp).
s32 BattleGetSeq(BattleWork* work, s32 type);
void BattleSetSeq(BattleWork* work, s32 type, s32 seq);
namespace ui {
// Copies `text` into announcement `work` (src/wld/btl/ui/ui_layer.cpp).
void SetAnnounceText(Manager::Work& work, const char* text);
}  // namespace ui

// The battle's sequences (the `type` of BattleGetSeq and BattleSetSeq).
enum {
    SEQ_STAGE = 0,
    SEQ_INIT = 1,
    SEQ_FIRST_ACT = 2,
    SEQ_TURN = 3,
    SEQ_PHASE = 4,
    SEQ_MOVE = 5,
    SEQ_ACT = 6,
    SEQ_END = 7,
};

// The states of the turn (BattleWork::m_SeqTurn).
const s32 SEQ_TURN_STATE_BASE = 0x3000000;

namespace {

// The time the turn's recoveries wait before going on (60 frames after a badge's recovery or a
// regeneration).
f32 s_WaitTime;
// The black Shy Guys' nozzle events of the Glitz Pit (the player's and the enemy's).
as::ContextHandle s_NozzlePlayerEvent;
as::ContextHandle s_NozzleEnemyEvent;

// The Glitz Pit's rule messages, by rule type: before the champion's match (by Mario's rank,
// "GSW_TOU_MARIO_RANK" above 10 or not) and from it on ("STG3_34").
const char* const s_ArenaRuleMessagesLow[69] = {
    "test", "stg3_tou_cp_011", "a", "stg3_tou_cp_012", "a", "stg3_tou_cp_014", "stg3_tou_cp_019", "a", "a", "a",
    "a", "stg3_tou_cp_020", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_010", "a",
    "stg3_tou_cp_018", "a", "a", "a", "a", "a", "stg3_tou_cp_015", "a", "a", "a",
    "a", "a", "stg3_tou_cp_016", "a", "a", "a", "a", "a", "a", "a",
    "a", "a", "a", "stg3_tou_cp_021", "a", "a", "a", "a", "stg3_tou_cp_013", "a",
    "a", "a", "a", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_017",
    "a", "a", "a", "stg3_tou_cp_024", "stg3_tou_cp_023", "stg3_tou_cp_022", "a", "a", "stg3_tou_cp_101",
};
const char* const s_ArenaRuleMessagesHigh[69] = {
    "a", "stg3_tou_cp_001", "a", "stg3_tou_cp_002", "a", "stg3_tou_cp_004", "stg3_tou_cp_008", "a", "a", "a",
    "a", "a", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_000", "a",
    "a", "a", "a", "a", "a", "a", "stg3_tou_cp_005", "a", "a", "a",
    "a", "a", "stg3_tou_cp_006", "a", "a", "a", "a", "a", "a", "a",
    "a", "a", "a", "stg3_tou_cp_009", "a", "a", "a", "a", "stg3_tou_cp_003", "a",
    "a", "a", "a", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_007",
    "a", "a", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_100",
};
const char* const s_ArenaRuleMessagesChampion[69] = {
    "a", "stg3_tou_cp_041", "a", "stg3_tou_cp_042", "a", "stg3_tou_cp_044", "stg3_tou_cp_049", "a", "a", "a",
    "a", "stg3_tou_cp_050", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_040", "a",
    "stg3_tou_cp_048", "a", "a", "a", "a", "a", "stg3_tou_cp_045", "a", "a", "a",
    "a", "a", "stg3_tou_cp_046", "a", "a", "a", "a", "a", "a", "a",
    "a", "a", "a", "stg3_tou_cp_051", "a", "a", "a", "a", "stg3_tou_cp_043", "a",
    "a", "a", "a", "a", "a", "a", "a", "a", "a", "stg3_tou_cp_047",
    "a", "a", "a", "stg3_tou_cp_054", "stg3_tou_cp_053", "stg3_tou_cp_052", "a", "a", "stg3_tou_cp_102",
};

// FAKE: the time the rule message of the Glitz Pit stays up (BattleWork 0x548, a pad in the
// header).
inline f32& RuleDispTime(BattleWork* work) { return *reinterpret_cast<f32*>(work->pad_548); }
// FAKE: the step of the turn's burn check (BattleWork 0x8, a pad in the header).
inline s32& FireCheckStep(BattleWork* work) { return *reinterpret_cast<s32*>(work->pad_8); }

// Runs `unit`'s event `event` with function `func` as its attack event, with `value` in the
// event's first local work.
__attribute__((always_inline)) inline void RunRecoveryEvent(BTLUNIT* unit, const char* event, const char* func,
                                                            s32 value) {
    as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    if (handle.get() != nullptr) {
        unit->m_AttackEventContext = handle;
        handle->m_BattleUnitId = unit->m_Id;
        handle.get()->m_LocalWork[0] = value;
    }
}

// As RunRecoveryEvent, the local word set through its integer reference (the command recoveries).
__attribute__((always_inline)) inline void RunRecoveryEventInt(BTLUNIT* unit, const char* event, const char* func,
                                                               s32 value) {
    as::ContextHandle handle = unit::RunUnitEvent(unit->m_UnitData->m_ScriptName, unit->m_Id, event, func, 0);
    if (handle.get() != nullptr) {
        unit->m_AttackEventContext = handle;
        handle->m_BattleUnitId = unit->m_Id;
        handle.get()->m_LocalWork[0].refInt() = value;
    }
}

// The sound and, for Mario and the partner, the vibration of a recovery.
__attribute__((always_inline)) inline void PlayRecoverySe(BTLUNIT* unit) {
    unit->playSePos("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    if (unit->m_KindId == unit::KIND_ID_MARIO || unit->m_KindId == unit::KIND_ID_PARTY) {
        unit->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    }
}

// Whether the unit can be counted down: alive and with HP left.
__attribute__((always_inline)) inline bool IsAlive(BTLUNIT* unit) {
    return unit->m_Status.m_KoTurn == 0 && unit->m_Hp >= 1;
}

// Whether the unit is alive (not KO'd by its status) and has HP left. BTLUNIT::checkStatus is inlined
// only at link time, so its turn and power come first in the frame (power at x29-4, as in main).
__attribute__((always_inline)) inline bool IsLiving(BTLUNIT* unit) {
    return !unit->checkStatus(STATUS_DEAD) && unit->m_Hp >= 1;
}

// Counts the sleep down by a turn; true when it ended.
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

// Counts a status kept in a turn and power pair down by a turn; true when it ended.
__attribute__((always_inline)) inline bool CountDownStatusDirect(BTLUNIT* unit, s32 type,
                                                                 s32 unit::UnitStatus::*turnField,
                                                                 s32 unit::UnitStatus::*powerField) {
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

// Counts status `type` of `unit` down by a turn, its power toward 0 as well; true when it ended.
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

// Counts status `type` of `unit` down by a turn, its power kept until the end; true when it ended.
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

// Whether the unit has a status: the turns of every status (the size, attack and defence changes by
// the sign of their power, the lowering ones taken off), as BTLUNIT::isDispStatus for the ones shown.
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

// FAKE: an empty function called after the block of the freeze state's count-down. Until it is
// inlined the block's end leads somewhere else than its two `continue`s, so the successful end keeps
// a block of its own and the loop's latch is copied for it, as in main.
inline void KeepBlock() {}

// Mario's recovery of his disabled commands: the event, then the sound and the vibration, each
// looking Mario up again.
__attribute__((always_inline)) inline void RunMarioCommandRecovery() {
    RunRecoveryEventInt(g_BattleWork->getMario(), "status_recovery", "subsetevt_status_recovery", -1);
    g_BattleWork->getMario()->getBodyParts()->playSe("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    g_BattleWork->getMario()->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
}

// The partner's recovery of its disabled commands.
__attribute__((always_inline)) inline void RunPartyCommandRecovery() {
    RunRecoveryEventInt(g_BattleWork->getParty(), "status_recovery", "subsetevt_status_recovery", -1);
    g_BattleWork->getParty()->getBodyParts()->playSe("SE_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
    g_BattleWork->getParty()->getBodyParts()->playSe("VIB_EFF_Condition_Recovery", 0.0f, 1.0f, 0.0f);
}

#if TTYD_VERSION >= 101
// The id of the battle's group (1.0.1 compares it with the tutorial lectures).
inline const char* BattleGroupId() {
    return g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_Id;
}
#endif

}  // namespace

// 1.0.1 skips the Happy Heart and Happy Flower badges in the tutorial lecture battles too (24740 bytes, was 24484 in
// 1.0.0; data/version_diff.csv). Main keeps &m_SeqTurn in x22 (CodeGenPrepare leaves the address unsunk once it has more
// than ~21 memory uses, so the lecture skips are separate blocks here: 23 uses; unit_fix_data.h and scene_obj.h are
// included so that BattleWork is one LLVM type with work.cpp's, else GVN splits the g_BattleWork phis and the uses
// stay below the limit).
// 0x71006bd2ec
void CommandWork::seqTurn() {
    // Whether a unit of the state at hand had something to show, and whether one recovered.
    bool any;
    bool recovered;
    for (;;) {
        switch (BattleGetSeq(g_BattleWork, SEQ_TURN)) {
        case SEQ_TURN_STATE_BASE + 0x9:
        case SEQ_TURN_STATE_BASE + 0xd:
        case SEQ_TURN_STATE_BASE + 0xf:
        case SEQ_TURN_STATE_BASE + 0x11:
        case SEQ_TURN_STATE_BASE + 0x13:
        case SEQ_TURN_STATE_BASE + 0x15:
        case SEQ_TURN_STATE_BASE + 0x17:
        case SEQ_TURN_STATE_BASE + 0x19:
        case SEQ_TURN_STATE_BASE + 0x1b:
        case SEQ_TURN_STATE_BASE + 0x1d:
        case SEQ_TURN_STATE_BASE + 0x1f:
        case SEQ_TURN_STATE_BASE + 0x21:
        case SEQ_TURN_STATE_BASE + 0x23:
        case SEQ_TURN_STATE_BASE + 0x25:
        case SEQ_TURN_STATE_BASE + 0x27:
        case SEQ_TURN_STATE_BASE + 0x29:
        case SEQ_TURN_STATE_BASE + 0x2b:
        case SEQ_TURN_STATE_BASE + 0x2d:
        case SEQ_TURN_STATE_BASE + 0x2f:
        case SEQ_TURN_STATE_BASE + 0x31:
        case SEQ_TURN_STATE_BASE + 0x33:
        case SEQ_TURN_STATE_BASE + 0x35:
        case SEQ_TURN_STATE_BASE + 0x37:
        case SEQ_TURN_STATE_BASE + 0x39:
        case SEQ_TURN_STATE_BASE + 0x3b:
        case SEQ_TURN_STATE_BASE + 0x3d:
        case SEQ_TURN_STATE_BASE + 0x3f:
        case SEQ_TURN_STATE_BASE + 0x41:
        case SEQ_TURN_STATE_BASE + 0x43:
        case SEQ_TURN_STATE_BASE + 0x45:
        case SEQ_TURN_STATE_BASE + 0x47:
        case SEQ_TURN_STATE_BASE + 0x49:
        case SEQ_TURN_STATE_BASE + 0x4b:
        case SEQ_TURN_STATE_BASE + 0x4d:
        case SEQ_TURN_STATE_BASE + 0x4f:
            // The odd states: wait for the events, then go on.
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            if (checkConcluded(false)) {
                BattleSetSeq(g_BattleWork, SEQ_STAGE, 3);
                BattleSetSeq(g_BattleWork, SEQ_END, 0x7000000);
                return;
            }
            g_BattleWork->consumeReserveItems();
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        case SEQ_TURN_STATE_BASE + 0:
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 1);
        case SEQ_TURN_STATE_BASE + 1:
            startTurn();
            s_WaitTime = 0.0f;
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            continue;
        case SEQ_TURN_STATE_BASE + 2:
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 3);
            continue;
        case SEQ_TURN_STATE_BASE + 3:
            if (g_BattleWork->m_Turn != 1) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 5);
                continue;
            }
            if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
                // The Glitz Pit shows the match's rule first.
                RuleDispTime(g_BattleWork) = data::GetParamData("SYS_MSG_RULE_DISP_FRAME", 0)->m_Value;
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                seqTurn();
                FieldBattleInfo* info = g_BattleWork->m_FieldBattleInfo;
                ui::Manager* manager = g_BattleWork->m_UIManager;
                const char* message;
                // FAKE: CompareNo works on the global pouch and never reads its object; main passes no
                // object at all (x0 is left as it is), which an object that is never set gives.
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
                f32 frames = RuleDispTime(g_BattleWork);
                uiWork.m_Values[0].m_Type = unit::UNITWORK_INT;
                uiWork.m_Values[0].m_Value = param;
                uiWork.m_Frames = frames;
                ui::SetAnnounceText(uiWork, message);
                g_BattleWork->m_UIManager->getUI<ui::UIArena>()->start();
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 5);
            continue;
        case SEQ_TURN_STATE_BASE + 4:
            // The rule message counts down; A or B skips it.
            if (RuleDispTime(g_BattleWork) != 0.0f) {
                RuleDispTime(g_BattleWork) -= pouch::g_PouchData->fieldTimeStep;
            }
            if (RuleDispTime(g_BattleWork) <= 0.0f || (g_BtlPads[0].m_Trigger[0] & (BTLPAD_A | BTLPAD_B))) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 5);
            }
            return;
        case SEQ_TURN_STATE_BASE + 5:
            // The status display waits 20 frames when a unit has a status to show.
            g_BattleWork->m_BattleFlags2 |= 3;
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
        case SEQ_TURN_STATE_BASE + 6:
            if (m_ActWaitTime > 0.0f) {
                m_ActWaitTime -= pouch::g_PouchData->fieldTimeStep;
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 7);
            continue;
        case SEQ_TURN_STATE_BASE + 7:
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 8);
            continue;
        case SEQ_TURN_STATE_BASE + 8: {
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
                BattleDamageDirect(unit::BTLID_SYSTEM, unit, nullptr, power, 0, 0, BTL_CODE_FLAG_LASTATTACK | BTL_CODE_DMG_NORMAL,
                                   30, 0, 0, true, unit::BTLID_SYSTEM, 0);
                any = true;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            if (!any) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
            }
            continue;
        }
        case SEQ_TURN_STATE_BASE + 0xa:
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
                    FireCheckStep(g_BattleWork) = 0;
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    goto next;
                }
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 2);
            continue;
        case SEQ_TURN_STATE_BASE + 0xb:
            // The burns of the units on fire.
            if (FireCheckStep(g_BattleWork) == 0) {
                FireCheckStep(g_BattleWork) = 1;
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
            } else if (FireCheckStep(g_BattleWork) != 1) {
                if (!waitAllActiveEvtEnd(false)) {
                    return;
                }
                if (checkConcluded(false)) {
                    BattleSetSeq(g_BattleWork, SEQ_STAGE, 3);
                    BattleSetSeq(g_BattleWork, SEQ_END, 0x7000000);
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
                    FireCheckStep(g_BattleWork)++;
                }
            }
            return;
        case SEQ_TURN_STATE_BASE + 0xc: {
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
                if (!(unit->m_Attribute & 0x40000000)) {
                    unit->m_HpGaugeFrom = unit->m_Hp;
                    unit->m_HpGaugeTo = unit->m_Hp;
                    unit->m_HpGaugeTimer = unit->m_HpGaugeTime;
                    unit->m_HpGaugeDelayTimer = unit->m_HpGaugeDelayTime;
                    unit->m_HpGaugeFlags |= 1;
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
        case SEQ_TURN_STATE_BASE + 0xe: {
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
        case SEQ_TURN_STATE_BASE + 0x10: {
            // The Happy Heart badges: a chance per badge to recover HP, lower at full HP.
            if (g_BattleWork->m_Turn < 2) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x12);
                seqTurn();
                return;
            }
#if TTYD_VERSION >= 101
            // Nor in the tutorial lectures (1.0.1).
            if (std::strcmp(BattleGroupId(), "gor_02_ac_lecture") == 0 ||
                std::strcmp(BattleGroupId(), "gor_02_sac_lecture") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x12);
                seqTurn();
                return;
            }
            if (std::strcmp(BattleGroupId(), "hei_02_03_lec_off_1") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x12);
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
        case SEQ_TURN_STATE_BASE + 0x12: {
            // The Happy Flower badges, for FP.
            if (g_BattleWork->m_Turn < 2) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x14);
                seqTurn();
                return;
            }
#if TTYD_VERSION >= 101
            // Nor in the tutorial lectures (1.0.1).
            if (std::strcmp(BattleGroupId(), "gor_02_ac_lecture") == 0 ||
                std::strcmp(BattleGroupId(), "gor_02_sac_lecture") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x14);
                seqTurn();
                return;
            }
            if (std::strcmp(BattleGroupId(), "hei_02_03_lec_off_1") == 0) {
                BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x14);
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
        case SEQ_TURN_STATE_BASE + 0x14: {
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
#define SEQ_TURN_STATUS(state, type, value)                                                          \
    case SEQ_TURN_STATE_BASE + state: {                                                             \
        recovered = false;                                                                                \
        any = false;                                                                                \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                        \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                                       \
            if (unit == nullptr) {                                                                  \
                continue;                                                                           \
            }                                                                                       \
            bool counted = false;                                                                   \
            if (IsAlive(unit) && CountDownStatus(unit, type, counted)) {                            \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", value); \
                any = true;                                                                         \
                recovered = true;                                                                   \
            }                                                                                       \
            if (recovered) {                                                                        \
                PlayRecoverySe(unit);                                                               \
            }                                                                                       \
        }                                                                                           \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                                  \
        if (!any) {                                                                                 \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                              \
        }                                                                                           \
        continue;                                                                                   \
    }
#define SEQ_TURN_STATUS_TURN(state, type)                                                           \
    case SEQ_TURN_STATE_BASE + state: {                                                             \
        recovered = false;                                                                                \
        any = false;                                                                                \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                        \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                                       \
            if (unit == nullptr) {                                                                  \
                continue;                                                                           \
            }                                                                                       \
            bool counted = false;                                                                   \
            if (IsAlive(unit) && CountDownStatusTurn(unit, type, counted)) {                       \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", -1);        \
                any = true;                                                                         \
                recovered = true;                                                                   \
            }                                                                                       \
            if (recovered) {                                                                        \
                PlayRecoverySe(unit);                                                               \
            }                                                                                       \
        }                                                                                           \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                                  \
        if (!any) {                                                                                 \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                              \
        }                                                                                           \
        continue;                                                                                   \
    }
        SEQ_TURN_STATUS(0x16, STATUS_STAN, -1)
        SEQ_TURN_STATUS(0x18, STATUS_GURUGURU, -1)
        SEQ_TURN_STATUS(0x1a, STATUS_CONFUSION, -1)
        SEQ_TURN_STATUS(0x1c, STATUS_BIRIBIRI, -1)
        SEQ_TURN_STATUS(0x1e, STATUS_DODGE, -1)
        SEQ_TURN_STATUS(0x20, STATUS_FIRE, -1)
        case SEQ_TURN_STATE_BASE + 0x22: {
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
                        if (unit->m_Status.m_FreezeKindId == unit::KIND_ID_MARIO) {
                            g_BattleWork->m_MarioFireDamageCount++;
                        } else if (unit->m_Status.m_FreezeKindId == unit::KIND_ID_PARTY) {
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
#define SEQ_TURN_STATUS_DIRECT(state, type, turnField, powerField, value)                           \
    case SEQ_TURN_STATE_BASE + state: {                                                             \
        recovered = false;                                                                                \
        any = false;                                                                                \
        for (s32 i = 0; i < UNIT_MAX; i++) {                                                        \
            BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, i);                                       \
            if (unit == nullptr) {                                                                  \
                continue;                                                                           \
            }                                                                                       \
            if (IsAlive(unit) && CountDownStatusDirect(unit, type, &unit::UnitStatus::turnField,    \
                                                       &unit::UnitStatus::powerField)) {            \
                RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", value); \
                any = true;                                                                         \
                recovered = true;                                                                   \
            }                                                                                       \
            if (recovered) {                                                                        \
                PlayRecoverySe(unit);                                                               \
            }                                                                                       \
        }                                                                                           \
        BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                                  \
        if (!any) {                                                                                 \
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);                                                              \
        }                                                                                           \
        continue;                                                                                   \
    }
        SEQ_TURN_STATUS_DIRECT(0x24, STATUS_BIG, m_SizeTurn, m_SizePower, STATUS_BIG)
        SEQ_TURN_STATUS_DIRECT(0x26, STATUS_SMALL, m_SizeTurn, m_SizePower, STATUS_SMALL)
        SEQ_TURN_STATUS_TURN(0x28, STATUS_POISON)
        SEQ_TURN_STATUS_DIRECT(0x2a, STATUS_TUYOTUYO, m_AttackTurn, m_AttackPower, -1)
        SEQ_TURN_STATUS_DIRECT(0x2c, STATUS_YOWAYOWA, m_AttackTurn, m_AttackPower, -1)
        SEQ_TURN_STATUS_TURN(0x2e, STATUS_HARD)
        SEQ_TURN_STATUS_TURN(0x30, STATUS_SOFT)
        SEQ_TURN_STATUS(0x32, STATUS_ALLERGY, -1)
        SEQ_TURN_STATUS_TURN(0x34, STATUS_REGENERATION_HP)
        SEQ_TURN_STATUS_TURN(0x36, STATUS_REGENERATION_FP)
        SEQ_TURN_STATUS(0x38, STATUS_TRANS, -1)
        SEQ_TURN_STATUS(0x3a, STATUS_QUICK, -1)
        case SEQ_TURN_STATE_BASE + 0x3c: {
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
                    unit->m_MultiItemState = 0;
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
                                unit->m_MultiItemState = 0;
                            } else {
                                unit->m_MoveCount = 0;
                                unit->m_MultiItemState = 11;
                            }
                        }
                    }
                    unit->m_ThisTurnMaxMoveCount = unit->m_MoveCount;
                    if (unit->m_MoveCount == 0) {
                        unit->m_MoveCount = 0;
                        unit->m_MultiItemState = 11;
                    }
                    RunRecoveryEvent(unit, "status_recovery", "subsetevt_status_recovery", -1);
                    any = true;
                    recovered = true;
                } else {
                    // FAKE: keeps the false paths merged before `if (recovered)` so SimplifyCFG does not duplicate
                    // the check onto KoTurn != 0 and turn == 0, shrinking `any`'s LiveInterval below the hoisted -1
                    // so greedy allocates -1 to w27 and `any` to w28 as in main (docs/FAKES.md).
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
        SEQ_TURN_STATUS(0x3e, STATUS_COUNTER, -1)
        SEQ_TURN_STATUS(0x40, STATUS_BOMB_COUNTER, STATUS_BOMB_COUNTER)
#undef SEQ_TURN_STATUS
#undef SEQ_TURN_STATUS_TURN
#undef SEQ_TURN_STATUS_DIRECT
        case SEQ_TURN_STATE_BASE + 0x42:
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
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x44);
            continue;
        case SEQ_TURN_STATE_BASE + 0x44:
        {
            if (g_BattleWork->m_MarioHammerDisableTurn > 0) {
                g_BattleWork->m_MarioHammerDisableTurn--;
                if (g_BattleWork->m_MarioHammerDisableTurn == 0) {
                    RunMarioCommandRecovery();
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    continue;
                }
            }
        }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x46);
            continue;
        case SEQ_TURN_STATE_BASE + 0x46:
        {
            if (g_BattleWork->m_MarioItemDisableTurn > 0) {
                g_BattleWork->m_MarioItemDisableTurn--;
                if (g_BattleWork->m_MarioItemDisableTurn == 0) {
                    RunMarioCommandRecovery();
                    BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                    continue;
                }
            }
        }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x48);
            continue;
        case SEQ_TURN_STATE_BASE + 0x48: {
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
        case SEQ_TURN_STATE_BASE + 0x4a: {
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
        case SEQ_TURN_STATE_BASE + 0x4c:
            // The end of a charm's power-up, then of its defence-up.
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) && g_BattleWork->m_MajinaiDone == 1) {
                g_BattleWork->m_MajinaiDone = 0;
                RunMarioCommandRecovery();
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x4e);
            continue;
        case SEQ_TURN_STATE_BASE + 0x4e:
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) && g_BattleWork->m_MajinaiDone == 2) {
                g_BattleWork->m_MajinaiDone = 0;
                RunMarioCommandRecovery();
                BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
                continue;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x50);
            continue;
        case SEQ_TURN_STATE_BASE + 0x50:
            if (s_WaitTime > 0.0f) {
                s_WaitTime -= pouch::g_PouchData->fieldTimeStep;
                return;
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x51);
            continue;
        case SEQ_TURN_STATE_BASE + 0x51:
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 0x52);
            BattleSetSeq(g_BattleWork, SEQ_PHASE, 0x4000000);
            continue;
        case SEQ_TURN_STATE_BASE + 0x52:
            seqPhase();
            return;
        case SEQ_TURN_STATE_BASE + 0x53:
            // The black Shy Guys of the Glitz Pit's nozzles go back.
            if (g_BattleWork->m_StageWork->m_NozzleTurnStarted || g_BattleWork->m_StageWork->m_NozzleWorkStarted) {
                g_BattleWork->m_Audience->runMemberEvent(200, true, "black_heiho_player", "btl_audience_kinopio_nozzle_return");
                s_NozzlePlayerEvent = g_BattleWork->m_Audience->runMemberEvent(
                    201, true, "black_heiho_player", "btl_audience_kinopio_nozzle_return");
                g_BattleWork->m_Audience->runMemberEvent(202, true, "black_heiho_enemy",
                                                         "btl_audience_kinopio_nozzle_return");
                s_NozzleEnemyEvent = g_BattleWork->m_Audience->runMemberEvent(
                    203, true, "black_heiho_enemy", "btl_audience_kinopio_nozzle_return");
            }
            BattleSetSeq(g_BattleWork, SEQ_TURN, BattleGetSeq(g_BattleWork, SEQ_TURN) + 1);
        case SEQ_TURN_STATE_BASE + 0x54: {
            BattleWork* current = g_BattleWork;
            if (current->m_StageWork->m_NozzleTurnStarted || current->m_StageWork->m_NozzleWorkStarted) {
                as::Context* context = s_NozzlePlayerEvent.get();
                if (context != nullptr && context->m_State == 1) {
                    return;
                }
                context = s_NozzleEnemyEvent.get();
                if (context != nullptr && context->m_State == 1) {
                    return;
                }
            }
            current->m_SeqTurn++;
        }
        case SEQ_TURN_STATE_BASE + 0x55:
            g_BattleWork->m_Audience->requestTurnEvents();
            BattleSetSeq(g_BattleWork, SEQ_TURN, SEQ_TURN_STATE_BASE + 1);
            g_BattleWork->m_BattleFlags &= ~BATTLEFLAG_TURN_RESET;
            return;
        default:
            return;
        }
    next:;
    }
}

}  // namespace btl
}  // namespace wld
