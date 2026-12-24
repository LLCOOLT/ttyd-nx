// The press-A-in-time action command (entry 0 of the action command table; the GameCube release's
// ac_timing_a.c): Mario's jumps and the stomps.

#include <cstdio>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_timing_a.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
/**
 * TimingA's windows by difficulty (11 steps each): up to `count` bounces the window is `frames` long; the
 * last step covers every count after.
 */
TimingAEntry g_TimingATableData[7][11] = {
    {{0, 10}, {1, 10}, {2, 10}, {3, 10}, {4, 10}, {5, 9}, {6, 8}, {7, 7}, {8, 6}, {9, 5}, {99999, 1}},
    {{0, 10}, {1, 9}, {2, 8}, {3, 7}, {4, 6}, {5, 5}, {6, 4}, {7, 4}, {8, 3}, {9, 2}, {99999, 1}},
    {{0, 9}, {1, 8}, {2, 7}, {3, 6}, {4, 5}, {5, 4}, {6, 3}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 8}, {1, 7}, {2, 6}, {3, 5}, {4, 4}, {5, 3}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 7}, {1, 6}, {2, 5}, {3, 4}, {4, 3}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 6}, {1, 5}, {2, 4}, {3, 3}, {4, 2}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 5}, {1, 4}, {2, 3}, {3, 2}, {4, 2}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
};

/** The windows above, a table for each difficulty. */
TimingAEntry* const g_TimingATables[] = {
    g_TimingATableData[0], g_TimingATableData[1], g_TimingATableData[2], g_TimingATableData[3],
    g_TimingATableData[4], g_TimingATableData[5], g_TimingATableData[6],
};

namespace ui {

template <>
UITimingA* Manager::getUI<UITimingA>() {
    return DynamicCast<UITimingA>(m_UIs[UI_INDEX_TIMING_A].get());
}

}  // namespace ui

namespace ac {

namespace {

// ACWork::m_Timer from AC_STEP_START on. Names invented.
const s32 TIMING_A_STEP_STOP = 1000;  // hides the display
const s32 TIMING_A_STEP_CLOSE_WAIT = 1001;  // waits a while
const s32 TIMING_A_STEP_CLOSED = 1002;

// The window steps of each weapon (rows "<weapon>_0" to "<weapon>_10" of the WeaponAC data).
const s32 TIMING_A_STEP_MAX = 11;

// The chance in a hundred that the command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

/** Whether A was pressed `frame` frames ago. */
inline u32 PressedA(s32 frame) { return (g_BtlPads[0].m_Trigger[frame] >> 8) & 1; }

}  // namespace

/** Reads the weapon's window lengths into the tables of the command's difficulty. */
void TimingASetup() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 difficulty = ac->m_Difficulty;
// Kept (possibly original): the original has this loop unrolled.
#pragma unroll
    for (s32 i = 0; i < TIMING_A_STEP_MAX; i++) {
        char name[0x100];
        sprintf(name, "%s_%d", ac->m_Weapon->m_Name, i);
        snd::fnd::StringFind<data::WeaponAC>& table = data::g_WeaponACTable;
        if (table.m_Sorted == nullptr) {
            continue;
        }
        u32 hash = snd::fnd::CalcCrc32(name, 0);
        auto* found = snd::fnd::StringFind<data::WeaponAC>::Search(table.m_Sorted, table.m_Count, hash, name, 0);
        if (found == nullptr || (*found)->m_Data == nullptr) {
            continue;
        }
        data::WeaponAC* weaponAC = (*found)->m_Data;
        g_TimingATables[difficulty][i].frames = weaponAC->m_Params[difficulty][0];
        g_TimingATables[0][i].params[0] = weaponAC->m_Params[0][1];
        g_TimingATables[0][i].params[1] = weaponAC->m_Params[0][2];
    }
}

/** Runs a frame of the command: 0 once it has closed, 1 otherwise. The result is judged by TimingAResult. */
s32 TimingAMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
        case AC_STEP_INIT:
            g_BattleWork->m_UIManager->getUI<ui::UITimingA>()->start();
            ac->m_ResultAC = ACRESULT_NONE;
            ac->m_Timer = AC_STEP_READY;
            ac->m_OutputParams[ACOUTPUTPARAM_TIMING_A_RESULT] = 0;
            ac->m_TimingFlags &= ~0xdu;
            return 1;
        case TIMING_A_STEP_STOP: {
            ac->m_EndWait = ac->m_ShortEndWait ? 10.0f : 60.0f;
            ui::UITimingA* display = g_BattleWork->m_UIManager->getUI<ui::UITimingA>();
            display->hide();
            display->m_State = ui::UITIMINGA_STATE_NONE;
            ac->m_Timer = TIMING_A_STEP_CLOSE_WAIT;
        }
            // fallthrough
        case TIMING_A_STEP_CLOSE_WAIT:
            ac->m_EndWait -= FrameStep();
            if (ac->m_EndWait <= 0.0f) {
                ac->m_Timer = TIMING_A_STEP_CLOSED;
            }
            return 1;
        case TIMING_A_STEP_CLOSED:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_StopFunc = nullptr;
            return 0;
        default:
            return 1;
    }
}

/**
 * The command's result: ACSTATUS_SUCCESS when A was pressed in the window (the last frames of the key
 * record, as many as the window step of the bounces so far), else ACSTATUS_FAILED. m_ResultAC and
 * the output parameter TIMING_A_RESULT tell why: AC_TIMING_A_RESULT_TYPE_SUCCESS, FAILED_LATE when not
 * pressed, FAILED_EARLY when mashed, NONE when pressed between the two parameters' frames.
 */
s32 TimingAResult() {
    ACWork* ac = g_BattleWork->m_AC;
    TimingAEntry* entry = g_TimingATables[ac->m_Difficulty];
    s32 count = ac->m_ResultCountAC;
    s32 frames;
    if (ac->m_TimingFlags & AC_TIMING_FLAG_TIMING_VARIABLE) {
        if (count >= 100000) {
            frames = 0;
        } else {
            while (count > entry->count) {
                entry++;
            }
            frames = entry->frames;
        }
    } else {
        frames = entry->frames;
    }

    if (!((ac->m_Flags & ACPROPERTY_CONFUSE_ACT) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT))) {
        s32 windowStart = ac->m_Params[0];
        s32 windowEnd = ac->m_Params[1];
        ac->m_Result = ACSTATUS_FAILED;
        // Presses in the frames before the window: two or more is mashing.
        u32 early = 0;
        for (s32 i = 0; i < windowStart; i++) {
            early += PressedA(i);
        }
        if (!(early >= 2)) {
            // A press between the window's start and end loses the command.
            u32 late = 0;
            u32 frame = windowStart;
            for (s32 n = windowEnd - windowStart; n > 0; n--) {
                late += PressedA(frame++);
            }
            if (late != 0) {
                ac->m_OutputParams[ACOUTPUTPARAM_TIMING_A_RESULT] = 0;
                ac->m_ResultAC = ACRESULT_NONE;
                return ACSTATUS_FAILED;
            }
            // A press in the timing frames succeeds.
            u32* trig = g_BtlPads[0].m_Trigger;
            if (frames > 0) {
                for (u64 i = 0; i < (u32)frames; i++, trig++) {
                    if ((*trig >> 8) & 1) {
                        ac->m_OutputParams[ACOUTPUTPARAM_TIMING_A_RESULT] = AC_TIMING_A_RESULT_TYPE_SUCCESS;
                        ac->m_Result = ACSTATUS_SUCCESS;
                        ac->m_ResultAC = ACRESULT_SUCCESS;
                        ac->m_ResultCountAC = count + 1;
                        return ACSTATUS_SUCCESS;
                    }
                }
            }
            if (early == 0) {
                ac->m_OutputParams[ACOUTPUTPARAM_TIMING_A_RESULT] = AC_TIMING_A_RESULT_TYPE_FAILED_LATE;
                ac->m_ResultAC = ACRESULT_FAILED_LATE;
                return ACSTATUS_FAILED;
            }
        }
        ac->m_OutputParams[ACOUTPUTPARAM_TIMING_A_RESULT] = AC_TIMING_A_RESULT_TYPE_FAILED_EARLY;
        ac->m_ResultAC = ACRESULT_FAILED_EARLY;
        return ACSTATUS_FAILED;
    }

    std::uniform_int_distribution<s32> dist(0, 99);
    s32 result = ACSTATUS_FAILED;
    if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
        ac->m_ResultCountAC++;
        result = ACSTATUS_SUCCESS;
    }
    ac->m_Result = result;
    return result;
}

/** Stops the action command: moves its step (ACWork::m_Timer) to the closing one. */
void TimingAStop() {
    g_BattleWork->m_AC->m_Timer = TIMING_A_STEP_STOP;
}

}  // namespace ac
}  // namespace btl
}  // namespace wld
