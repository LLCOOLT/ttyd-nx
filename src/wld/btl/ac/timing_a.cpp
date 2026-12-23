// The press-A-in-time action command (unit unknown/7100460680, entry 0 of the action command
// table at 0x7100ecefe0; the GameCube release's ac_timing_a.c): Mario's jumps and the stomps.

#include <cstdio>
#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui_timing_a.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
// TimingA's windows by difficulty (0x7100ecf340, 11 steps each): up to `count` bounces the
// window is `frames` long; the last step covers every count after.
TimingAEntry g_TimingATableData[7][11] = {
    {{0, 10}, {1, 10}, {2, 10}, {3, 10}, {4, 10}, {5, 9}, {6, 8}, {7, 7}, {8, 6}, {9, 5}, {99999, 1}},
    {{0, 10}, {1, 9}, {2, 8}, {3, 7}, {4, 6}, {5, 5}, {6, 4}, {7, 4}, {8, 3}, {9, 2}, {99999, 1}},
    {{0, 9}, {1, 8}, {2, 7}, {3, 6}, {4, 5}, {5, 4}, {6, 3}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 8}, {1, 7}, {2, 6}, {3, 5}, {4, 4}, {5, 3}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 7}, {1, 6}, {2, 5}, {3, 4}, {4, 3}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 6}, {1, 5}, {2, 4}, {3, 3}, {4, 2}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
    {{0, 5}, {1, 4}, {2, 3}, {3, 2}, {4, 2}, {5, 2}, {6, 2}, {7, 2}, {8, 1}, {9, 1}, {99999, 1}},
};

// 0x7100ecf308
TimingAEntry* const g_TimingATables[] = {
    g_TimingATableData[0], g_TimingATableData[1], g_TimingATableData[2], g_TimingATableData[3],
    g_TimingATableData[4], g_TimingATableData[5], g_TimingATableData[6],
};

namespace ui {

// 0x7100460ddc
template <>
UITimingA* Manager::getUI<UITimingA>() {
    return DynamicCast<UITimingA>(m_UIs[UI_INDEX_TIMING_A].get());
}

}  // namespace ui

namespace ac {

namespace {

// The window steps of each weapon (rows "<weapon>_0" to "<weapon>_10" of the WeaponAC data).
const s32 TIMING_A_STEP_MAX = 11;

// ACWork::m_TimingFlags: the window narrows with the bounces (TimingAResult).
const u32 TIMING_A_FLAG_BY_COUNT = 2;

// The chance in a hundred that the command played by itself succeeds (none).
// BUG: a roll of 0 to 99 is tested with `<`, so it never succeeds.
const s32 AUTO_SUCCESS_RATE = 0;

inline f32 FrameStep() { return pouch::g_PouchData->fieldTimeStep; }

// Whether A was pressed `frame` frames ago.
inline u32 PressedA(s32 frame) { return (g_BtlPads[0].m_Trigger[frame] >> 8) & 1; }

}  // namespace

// Reads the weapon's window lengths into the tables of the command's difficulty.
// 0x7100460680
void TimingASetup() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 difficulty = ac->m_Difficulty;
// Kept (possibly original): the loop is unrolled as in main.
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

// Runs a frame of the command: 0 once it has closed, 1 otherwise. The result is judged by
// TimingAResult.
// 0x7100460cd0
s32 TimingAMain() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_Timer) {
        case 0:
            g_BattleWork->m_UIManager->getUI<ui::UITimingA>()->start();
            ac->m_ResultAC = 0;
            ac->m_Timer = 99;
            ac->m_OutputParams[0] = 0;
            ac->m_TimingFlags &= ~0xdu;
            return 1;
        case 1000: {
            ac->m_EndWait = ac->m_ShortEndWait ? 10.0f : 60.0f;
            ui::UITimingA* display = g_BattleWork->m_UIManager->getUI<ui::UITimingA>();
            display->hide();
            display->m_State = ui::UITIMINGA_STATE_NONE;
            ac->m_Timer = 1001;
        }
            // fallthrough
        case 1001:
            ac->m_EndWait -= FrameStep();
            if (ac->m_EndWait <= 0.0f) {
                ac->m_Timer = 1002;
            }
            return 1;
        case 1002:
            ac->m_MainFunc = nullptr;
            ac->m_ResultFunc = nullptr;
            ac->m_StopFunc = nullptr;
            return 0;
        default:
            return 1;
    }
}

// The command's result: AC_RESULT_SUCCESS when A was pressed in the window (the last frames
// of the key record, as many as the window step of the bounces so far), else
// AC_RESULT_MISS. m_ResultAC and m_OutputParams[0] tell why: 3 in time, 2 not pressed, 1
// pressed too early, 0 pressed before the window's end.
// 0x7100460ee0
s32 TimingAResult() {
    ACWork* ac = g_BattleWork->m_AC;
    TimingAEntry* entry = g_TimingATables[ac->m_Difficulty];
    s32 count = ac->m_ResultCountAC;
    s32 frames;
    if (ac->m_TimingFlags & TIMING_A_FLAG_BY_COUNT) {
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

    // The auto (confused) branch is written last: main places its join block (the m_Result store)
    // just before the return block, so post-RA tail duplication leaves it alone.
    if (!((ac->m_Flags & AC_FLAG_AUTO) && (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT))) {
        s32 windowStart = ac->m_Params[0];
        s32 windowEnd = ac->m_Params[1];
        ac->m_Result = AC_RESULT_MISS;
        // Presses in the frames before the window: two or more is mashing.
        u32 early = 0;
        for (s32 i = 0; i < windowStart; i++) {
            early += PressedA(i);
        }
        if (!(early >= 2)) {
            // A press between the window's start and end loses the command. Counted down from the
            // window's length (main's guard is a signed `subs; b.le`, the frame index stays 32 bit).
            u32 late = 0;
            u32 frame = windowStart;
            for (s32 n = windowEnd - windowStart; n > 0; n--) {
                late += PressedA(frame++);
            }
            if (late != 0) {
                ac->m_OutputParams[0] = 0;
                ac->m_ResultAC = 0;
                return AC_RESULT_MISS;
            }
            // A press in the timing frames succeeds. A pointer walk: main's loop steps the pointer
            // before the counter (LSR follows the IV's use order L7).
            u32* trig = g_BtlPads[0].m_Trigger;
            if (frames > 0) {
                for (u64 i = 0; i < (u32)frames; i++, trig++) {
                    if ((*trig >> 8) & 1) {
                        ac->m_OutputParams[0] = 3;
                        ac->m_Result = AC_RESULT_SUCCESS;
                        ac->m_ResultAC = 3;
                        ac->m_ResultCountAC = count + 1;
                        return AC_RESULT_SUCCESS;
                    }
                }
            }
            if (early == 0) {
                ac->m_OutputParams[0] = 2;
                ac->m_ResultAC = 2;
                return AC_RESULT_MISS;
            }
        }
        ac->m_OutputParams[0] = 1;
        ac->m_ResultAC = 1;
        return AC_RESULT_MISS;
    }

    std::uniform_int_distribution<s32> dist(0, 99);
    s32 result = AC_RESULT_MISS;
    if (dist(math::g_RandomEngine) < AUTO_SUCCESS_RATE) {
        ac->m_ResultCountAC++;
        result = AC_RESULT_SUCCESS;
    }
    ac->m_Result = result;
    return result;
}

// Stops the action command: moves its step (ACWork::m_Timer) to the closing one.
// 0x7100461130
void TimingAStop() {
    g_BattleWork->m_AC->m_Timer = 1000;
}

}  // namespace ac
}  // namespace btl
}  // namespace wld
