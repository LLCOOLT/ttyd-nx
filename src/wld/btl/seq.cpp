// The battle's sequence: the state machines that run the phases of a turn.
//
// DRAFT, INCOMPLETE (written without a build): only the dispatcher and the first states of the
// turn-phase machine 0x71006bd2ec are here, read from its first 0x460 bytes. The jump table at
// 0x7100d32b70 (86 u16 entries) is not decoded, so the case values below are guesses from the
// order of the code; the remaining states are not written.

#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {

// The states of the turn phase (BattleWork field 0x560).
const s32 SEQ_TURN_STATE_BASE = 0x3000000;

// FAKE: BattleWork fields this file reads that the header does not name yet.
static inline s32& SeqState(BattleWork* work) {
    return *reinterpret_cast<s32*>(reinterpret_cast<u8*>(work) + 0x560);
}
static inline u32& SeqFlags544(BattleWork* work) {
    return *reinterpret_cast<u32*>(reinterpret_cast<u8*>(work) + 0x544);
}
static inline s32& SeqField8(BattleWork* work) {
    return *reinterpret_cast<s32*>(reinterpret_cast<u8*>(work) + 0x8);
}

// The time the status display waits (0x71025b3108).
extern f32 g_SeqWaitTime;

// 0x71006bd2ec
void CommandWork::seqTurn() {
    for (;;) {
        BattleWork* work = g_BattleWork;
        switch (SeqState(work)) {
        case SEQ_TURN_STATE_BASE + 0:
            SeqState(work) = SEQ_TURN_STATE_BASE + 1;
            startTurn();
            g_SeqWaitTime = 0.0f;
            // falls into the wait for the phase event
        case SEQ_TURN_STATE_BASE + 1:
            if (!waitAllActiveEvtEnd(false)) {
                return;
            }
            if (checkConcluded(false)) {
                // 0x6c3180: not read
                return;
            }
            g_BattleWork->consumeReserveItems();
            SeqState(g_BattleWork)++;
            continue;
        case SEQ_TURN_STATE_BASE + 2:
            SeqState(work) = SEQ_TURN_STATE_BASE + 3;
            continue;
        case SEQ_TURN_STATE_BASE + 3:
            if (work->m_Turn != 1) {
                // 0x6c1bec: not read
                return;
            }
            if (*reinterpret_cast<s32*>(reinterpret_cast<u8*>(work->m_FieldBattleInfo) + 0x490) != 0) {
                // 0x6c30c4: not read
                return;
            }
            SeqState(work) = SEQ_TURN_STATE_BASE + 5;
            continue;
        case SEQ_TURN_STATE_BASE + 5:
            // The first strike: waits 20 frames when a unit has a status to show.
            SeqFlags544(work) |= 3;
            m_ActWaitTime = 0.0f;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                unit::BTLUNIT* unit = work->m_Units[i];
                if (unit == nullptr) {
                    continue;
                }
                // The sum of the unit's status turns at 0x48c-0x500 (negative powers at
                // 0x4b8-0x4cc subtracted): not written field by field.
                s32 sum = 0;
                if (sum != 0) {
                    m_ActWaitTime = 20.0f;
                }
            }
            // falls into the phase event wait (0x6bd394)
            g_BattleWork->consumeReserveItems();
            SeqState(g_BattleWork)++;
            continue;
        case SEQ_TURN_STATE_BASE + 6:
            if (m_ActWaitTime > 0.0f) {
                // 0x6c2e34: counts the timer down; not read
                return;
            }
            SeqState(work) = SEQ_TURN_STATE_BASE + 7;
            continue;
        case SEQ_TURN_STATE_BASE + 7:
            SeqState(work) = SEQ_TURN_STATE_BASE + 8;
            continue;
        case SEQ_TURN_STATE_BASE + 0xa: {
            // A unit that is alive (status 0x1b off, HP above 0) and has status 8 clears field 8.
            bool found = false;
            for (s32 i = 0; i < UNIT_MAX; i++) {
                unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
                if (unit == nullptr) {
                    continue;
                }
                s32 turn;
                s32 power;
                unit->getStatus(0x1b, &turn, &power);
                if (turn != 0) {
                    continue;
                }
                if (*reinterpret_cast<s32*>(reinterpret_cast<u8*>(unit) + 0x46c) < 1) {
                    continue;
                }
                unit->getStatus(8, &turn, &power);
                if (power > 0) {
                    SeqField8(g_BattleWork) = 0;
                    g_BattleWork->consumeReserveItems();
                    SeqState(g_BattleWork)++;
                    found = true;
                    break;
                }
            }
            if (!found) {
                SeqState(g_BattleWork) += 2;
            }
            continue;
        }
        default:
            // States 0x3000004, 8, 9 and 0xb-0x55 (code from +0x24c on): not written. They cover
            // the "Direct" damage of status 4 (Vivian excepted), the happy_heart and
            // happy_flower recoveries (subsetevt_happy_heart), and the phase's events.
            return;
        }
    }
}

}  // namespace btl
}  // namespace wld
