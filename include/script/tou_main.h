#pragma once

// The fighters of the Glitz Pit and their ranking (src/script/tou_main.cpp).

#include "types.h"

namespace tou_main {

// One fighter of the tournament (0xc bytes).
struct Fighter {
    u16 won : 1;         // 0: the last match was won
    u16 excluded : 1;    // 1: not counted in the ranking
    u16 inactive : 1;    // 2: not in the exhibition list
    u16 exhibition : 1;  // 3: takes part in exhibition matches
    u16 pad_4 : 12;
    s32 id;              // 0x04
    union {
        s16 score;       // 0x08: the ranking sorts by it
        u8 points[2];    // 0x08: GSW_TOU_MATCH_POINT_R%02d_%1d
    };
    s16 pad_a;
};
static_assert(sizeof(Fighter) == 0xc, "Fighter layout");
static_assert(offsetof(Fighter, points) == 0x8, "Fighter layout");

struct Ranking {
    s32 count;          // 0x00
    Fighter* fighters;  // 0x08
};
static_assert(sizeof(Ranking) == 0x10, "Ranking layout");
static_assert(offsetof(Ranking, fighters) == 0x8, "Ranking layout");

// The fighters. Hidden: main reaches them directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Ranking g_Ranking;  // 0x710260a360

// Brings the ranking up to date after a match (0x7100a37c60).
void UpdateRanking();

// The rank of the player: the fighters ranked above the first one out of the ranking.
s32 GetPlayerRank();
// How far the story of the arena is: 4 after the reentry of chapter 5, 3 after the return from
// Glitzville's end, 2 from the event STG3_32 on, 1 from STG3_04 on, else 0.
u32 GetArenaPhase();
// The fighter `index` of the member selection list (`exhibition`: the exhibition list) and its
// name, its name in the window, and its index in the fighter table (-1: none).
const char* GetListFighterName(s32 index, bool exhibition);
const char* GetListFighterSelectMsg(s32 index, bool exhibition);
s32 GetListFighterNo(s32 index);
// How many fighters the list has, and whether its fighter `index` is out of the ranking (the
// player's row). Only copies inlined at the link exist (TouRanking::update).
s32 GetListFighterCount(bool exhibition);
bool IsListFighterInactive(s32 index);

}  // namespace tou_main
