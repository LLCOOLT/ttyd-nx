// The script namespace `tou_main`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "pouch/gsw_event.h"
#include "pouch/switch.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace tou_main_native {
HIDDEN void rankingInit();
HIDDEN void rankingExit();
HIDDEN void evt_rankingReset();
HIDDEN void evt_tou_get_fighter_num();
HIDDEN void evt_tou_get_fighter_tribe();
HIDDEN void evt_tou_get_rule_info();
}  // namespace tou_main_native

using namespace tou_main_native;

namespace tou_main {

// One fighter of the tournament (0xc bytes).
struct Fighter {
    u16 won : 1;         // 0: the last match was won
    u16 excluded : 1;    // 1: not counted in the ranking
    u16 inactive : 1;    // 2: not in the exhibition list
    u16 exhibition : 1;  // 3: takes part in exhibition matches
    u16 pad_4 : 12;
    s32 id;              // 0x4
    s32 pad_8;
};

struct Ranking {
    s32 count;
    Fighter* fighters;
};

// The fighters. Hidden: the ranking's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Ranking g_Ranking;  // 0x710260a360

// Brings the ranking up to date after a match (0x7100a37c60).
void UpdateRanking();

}  // namespace tou_main

// What the script says about a fighter (0x40 bytes).
struct FighterData {
    u32 flags;
    const char* name;       // 0x08 (evt_tou_get_fighter_info)
    const char* name2;      // 0x10 (evt_tou_get_fighter_name2)
    const char* btlID;      // 0x18: the battle, also the tribe (evt_tou_get_fighter_tribe)
    const char* msg1;       // 0x20 (evt_tou_get_fighter_battle_msg)
    const char* msg2;       // 0x28
    const char* selectMsg;  // 0x30: the name in the member selection window
    s32 value;              // 0x38
};

// The fighters before the event STG3_34 (0x7100efc3d8) and from it on (0x7100efc9d8).
static const FighterData s_Fighters[24] = {
    {0x4, "stg3_tou_sensyu_00", "stg3_tou_sensyu2_00", "tou_champ", "stg3_tou_400_02", "stg3_tou_400_03", "Wdw_Select_Arena_Member_Type00", 250},
    {0x1001, "stg3_tou_sensyu_01", "stg3_tou_sensyu2_01", "tou_rank_1", "stg3_tou_118_00", "stg3_tou_118_01", "Wdw_Select_Arena_Member_Type01", 200},
    {0x1, "stg3_tou_sensyu_02", "stg3_tou_sensyu2_02", "tou_rank_2", "stg3_tou_118_02", "stg3_tou_118_03", "Wdw_Select_Arena_Member_Type02", 180},
    {0x1, "stg3_tou_sensyu_03", "stg3_tou_sensyu2_03", "tou_rank_3", "stg3_tou_118_04", "stg3_tou_118_05", "Wdw_Select_Arena_Member_Type03", 170},
    {0x1, "stg3_tou_sensyu_04", "stg3_tou_sensyu2_04", "tou_rank_4", "stg3_tou_118_06", "stg3_tou_118_07", "Wdw_Select_Arena_Member_Type04", 160},
    {0x1, "stg3_tou_sensyu_05", "stg3_tou_sensyu2_05", "tou_rank_5", "stg3_tou_118_08", "stg3_tou_118_09", "Wdw_Select_Arena_Member_Type05", 150},
    {0x1, "stg3_tou_sensyu_06", "stg3_tou_sensyu2_06", "tou_rank_6", "stg3_tou_118_10", "stg3_tou_118_11", "Wdw_Select_Arena_Member_Type06", 140},
    {0x1, "stg3_tou_sensyu_07", "stg3_tou_sensyu2_07", "tou_rank_7", "stg3_tou_118_12", "stg3_tou_118_13", "Wdw_Select_Arena_Member_Type07", 130},
    {0x1, "stg3_tou_sensyu_08", "stg3_tou_sensyu2_08", "tou_rank_8", "stg3_tou_118_14", "stg3_tou_118_15", "Wdw_Select_Arena_Member_Type08", 120},
    {0x1, "stg3_tou_sensyu_09", "stg3_tou_sensyu2_09", "tou_rank_9", "stg3_tou_118_16", "stg3_tou_118_17", "Wdw_Select_Arena_Member_Type09", 110},
    {0x801, "stg3_tou_sensyu_10", "stg3_tou_sensyu2_10", "tou_rank_10", "stg3_tou_118_18", "stg3_tou_118_19", "Wdw_Select_Arena_Member_Type10", 100},
    {0x102, "stg3_tou_sensyu_11", "stg3_tou_sensyu2_11", "tou_rank_11", "stg3_tou_118_20", "stg3_tou_118_21", "Wdw_Select_Arena_Member_Type11", 90},
    {0x2, "stg3_tou_sensyu_12", "stg3_tou_sensyu2_12", "tou_rank_12", "stg3_tou_118_22", "stg3_tou_118_23", "Wdw_Select_Arena_Member_Type12", 80},
    {0x2, "stg3_tou_sensyu_13", "stg3_tou_sensyu2_13", "tou_rank_13", "stg3_tou_118_24", "stg3_tou_118_25", "Wdw_Select_Arena_Member_Type13", 70},
    {0x2, "stg3_tou_sensyu_14", "stg3_tou_sensyu2_14", "tou_rank_14", "stg3_tou_118_26", "stg3_tou_118_27", "Wdw_Select_Arena_Member_Type14", 60},
    {0x2, "stg3_tou_sensyu_15", "stg3_tou_sensyu2_15", "tou_rank_15", "stg3_tou_118_28", "stg3_tou_118_29", "Wdw_Select_Arena_Member_Type15", 50},
    {0x2, "stg3_tou_sensyu_16", "stg3_tou_sensyu2_16", "tou_rank_16", "stg3_tou_118_30", "stg3_tou_118_31", "Wdw_Select_Arena_Member_Type16", 40},
    {0x2, "stg3_tou_sensyu_17", "stg3_tou_sensyu2_17", "tou_rank_17", "stg3_tou_118_32", "stg3_tou_118_33", "Wdw_Select_Arena_Member_Type17", 30},
    {0x202, "stg3_tou_sensyu_18", "stg3_tou_sensyu2_18", "tou_rank_18", "stg3_tou_118_34", "stg3_tou_118_35", "Wdw_Select_Arena_Member_Type18", 20},
    {0x402, "stg3_tou_sensyu_19", "stg3_tou_sensyu2_19", "tou_rank_19", "stg3_tou_118_36", "stg3_tou_118_36_01", "Wdw_Select_Arena_Member_Type19", 10},
    {0x8, "stg3_tou_sensyu_20", "stg3_tou_sensyu2_20", "tou_rank_19", nullptr, nullptr, "Wdw_Select_Arena_Member_Type20", 0},
    {0x2, "stg3_tou_sensyu_21", "stg3_tou_sensyu2_21", "tou_add_1", "stg3_tou_118_36_02", "stg3_tou_118_36_03", "Wdw_Select_Arena_Member_Type21", 5},
    {0x2, "stg3_tou_sensyu_22", "stg3_tou_sensyu2_22", "tou_add_2", "stg3_tou_118_36_04", "stg3_tou_118_36_05", "Wdw_Select_Arena_Member_Type22", 0},
    {0x2000, "stg3_tou_re_359", "stg3_tou_re_360", "tou_exhibition", "stg3_tou_princemush_14", "stg3_tou_princemush_09", "Wdw_Select_Arena_Member_Type23", 0},
};
static const FighterData s_FightersLater[24] = {
    {0x4, "stg3_tou_re_315", "stg3_tou_re_338", "tou_champ", "stg3_tou_re_289", "stg3_tou_re_290", "Wdw_Select_Arena_Member_Type00", 250},
    {0x1001, "stg3_tou_re_316", "stg3_tou_re_339", "tou_rank_1", "stg3_tou_118_00", "stg3_tou_118_01", "Wdw_Select_Arena_Member_Type01", 200},
    {0x1, "stg3_tou_re_317", "stg3_tou_re_340", "tou_rank_2", "stg3_tou_118_02", "stg3_tou_118_03", "Wdw_Select_Arena_Member_Type02", 180},
    {0x1, "stg3_tou_re_318", "stg3_tou_re_341", "tou_rank_3", "stg3_tou_118_04", "stg3_tou_118_05", "Wdw_Select_Arena_Member_Type03", 170},
    {0x1, "stg3_tou_re_319", "stg3_tou_re_342", "tou_rank_4", "stg3_tou_118_06", "stg3_tou_118_07", "Wdw_Select_Arena_Member_Type04", 160},
    {0x1, "stg3_tou_re_320", "stg3_tou_re_343", "tou_rank_5", "stg3_tou_118_08", "stg3_tou_118_09", "Wdw_Select_Arena_Member_Type05", 150},
    {0x1, "stg3_tou_re_321", "stg3_tou_re_344", "tou_rank_6", "stg3_tou_118_10", "stg3_tou_118_11", "Wdw_Select_Arena_Member_Type06", 140},
    {0x1, "stg3_tou_re_322", "stg3_tou_re_345", "tou_rank_7", "stg3_tou_118_12", "stg3_tou_118_13", "Wdw_Select_Arena_Member_Type07", 130},
    {0x1, "stg3_tou_re_323", "stg3_tou_re_346", "tou_rank_8", "stg3_tou_118_14", "stg3_tou_118_15", "Wdw_Select_Arena_Member_Type08", 120},
    {0x1, "stg3_tou_re_324", "stg3_tou_re_347", "tou_rank_9", "stg3_tou_118_16", "stg3_tou_118_17", "Wdw_Select_Arena_Member_Type09", 110},
    {0x801, "stg3_tou_re_325", "stg3_tou_re_348", "tou_rank_10", "stg3_tou_118_18", "stg3_tou_274", "Wdw_Select_Arena_Member_Type10", 100},
    {0x102, "stg3_tou_re_326", "stg3_tou_re_349", "tou_rank_11", "stg3_tou_118_20", "stg3_tou_118_21", "Wdw_Select_Arena_Member_Type11", 90},
    {0x2, "stg3_tou_re_327", "stg3_tou_re_350", "tou_rank_12", "stg3_tou_118_22", "stg3_tou_118_23", "Wdw_Select_Arena_Member_Type12", 80},
    {0x2, "stg3_tou_re_328", "stg3_tou_re_351", "tou_rank_13", "stg3_tou_118_24", "stg3_tou_118_25", "Wdw_Select_Arena_Member_Type13", 70},
    {0x2, "stg3_tou_re_329", "stg3_tou_re_352", "tou_rank_14", "stg3_tou_118_26", "stg3_tou_118_27", "Wdw_Select_Arena_Member_Type14", 60},
    {0x2, "stg3_tou_re_330", "stg3_tou_re_353", "tou_rank_15", "stg3_tou_118_28", "stg3_tou_118_29", "Wdw_Select_Arena_Member_Type15", 50},
    {0x2, "stg3_tou_re_331", "stg3_tou_re_354", "tou_rank_16", "stg3_tou_118_30", "stg3_tou_118_31", "Wdw_Select_Arena_Member_Type16", 40},
    {0x2, "stg3_tou_re_332", "stg3_tou_re_355", "tou_rank_17", "stg3_tou_118_32", "stg3_tou_118_33", "Wdw_Select_Arena_Member_Type17", 30},
    {0x202, "stg3_tou_re_333", "stg3_tou_re_356", "tou_rank_18", "stg3_tou_118_34", "stg3_tou_118_35", "Wdw_Select_Arena_Member_Type18", 20},
    {0x402, "stg3_tou_re_334", "stg3_tou_re_357", "tou_rank_19", "stg3_tou_118_36", "stg3_tou_85", "Wdw_Select_Arena_Member_Type19", 10},
    {0x8, "stg3_tou_re_335", "stg3_tou_re_358", "tou_rank_19", nullptr, nullptr, "Wdw_Select_Arena_Member_Type20", 0},
    {0x2, "stg3_tou_sensyu_21", "stg3_tou_sensyu2_21", "tou_add_1", "stg3_tou_118_36_02", "stg3_tou_118_36_03", "Wdw_Select_Arena_Member_Type21", 5},
    {0x2, "stg3_tou_sensyu_22", "stg3_tou_sensyu2_22", "tou_add_2", "stg3_tou_118_36_04", "stg3_tou_118_36_05", "Wdw_Select_Arena_Member_Type22", 0},
    {0x2000, "stg3_tou_re_359", "stg3_tou_re_360", "tou_exhibition", "stg3_tou_princemush_14", "stg3_tou_princemush_09", "Wdw_Select_Arena_Member_Type23", 300},
};

// A match rule (0x40 bytes): its id and two parameters, and its explanation and help messages in
// the minor league, the major league and after the event STG3_34.
struct Rule {
    s32 ruleId;
    s32 p0;
    s32 p1;
    const char* msg[3][2];
};

// The rules (0x7100efcfd8).
static const Rule s_Rules[19] = {
    {18, 3, 3, {{"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}, {"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}, {"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}}},
    {18, 5, 5, {{"stg3_tou_107_01", "stg3_tou_cp_010_gba"}, {"stg3_tou_107_01", "stg3_tou_cp_010_gba"}, {"stg3_tou_re_362", "stg3_tou_cp_040_gba"}}},
    {1, 1, 1, {{"stg3_tou_107_02_minor", "stg3_tou_cp_001_gba"}, {"stg3_tou_107_02", "stg3_tou_cp_011_gba"}, {"stg3_tou_re_363", "stg3_tou_cp_041_gba"}}},
    {3, 1, 1, {{"stg3_tou_107_03_minor", "stg3_tou_cp_002_gba"}, {"stg3_tou_107_03", "stg3_tou_cp_012_gba"}, {"stg3_tou_re_364", "stg3_tou_cp_042_gba"}}},
    {48, 1, 1, {{"stg3_tou_107_04_minor", "stg3_tou_cp_003_gba"}, {"stg3_tou_107_04", "stg3_tou_cp_013_gba"}, {"stg3_tou_re_365", "stg3_tou_cp_043_gba"}}},
    {5, 1, 1, {{"stg3_tou_107_05_minor", "stg3_tou_cp_004_gba"}, {"stg3_tou_107_05", "stg3_tou_cp_014_gba"}, {"stg3_tou_re_366", "stg3_tou_cp_044_gba"}}},
    {26, 1, 1, {{"stg3_tou_107_06_minor", "stg3_tou_cp_005_gba"}, {"stg3_tou_107_06", "stg3_tou_cp_015_gba"}, {"stg3_tou_re_367", "stg3_tou_cp_045_gba"}}},
    {32, 1, 1, {{"stg3_tou_107_07_minor", "stg3_tou_cp_006_gba"}, {"stg3_tou_107_07", "stg3_tou_cp_016_gba"}, {"stg3_tou_re_368", "stg3_tou_cp_046_gba"}}},
    {59, 5, 5, {{"stg3_tou_107_08_minor", "stg3_tou_cp_007_gba"}, {"stg3_tou_107_08", "stg3_tou_cp_017_gba"}, {"stg3_tou_re_369", "stg3_tou_cp_047_gba"}}},
    {6, 1, 1, {{"stg3_tou_107_12_minor", "stg3_tou_cp_008_gba"}, {"stg3_tou_107_12", "stg3_tou_cp_019_gba"}, {"stg3_tou_re_371", "stg3_tou_cp_049_gba"}}},
    {43, 1, 1, {{"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}, {"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}, {"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}}},
    {11, 20, 20, {{"stg3_tou_107_13", "stg3_tou_cp_020_gba"}, {"stg3_tou_107_13", "stg3_tou_cp_020_gba"}, {"stg3_tou_re_372", "stg3_tou_cp_050_gba"}}},
    {43, 3, 3, {{"stg3_tou_107_16", "stg3_tou_cp_021_gba"}, {"stg3_tou_107_16", "stg3_tou_cp_021_gba"}, {"stg3_tou_re_373", "stg3_tou_cp_051_gba"}}},
    {65, 3, 3, {{"stg3_tou_107_17", "stg3_tou_cp_022_gba"}, {"stg3_tou_107_17", "stg3_tou_cp_022_gba"}, {"stg3_tou_re_374", "stg3_tou_cp_052_gba"}}},
    {64, 255, 255, {{"stg3_tou_107_19", "stg3_tou_cp_023_gba"}, {"stg3_tou_107_19", "stg3_tou_cp_023_gba"}, {"stg3_tou_re_375", "stg3_tou_cp_053_gba"}}},
    {63, 255, 255, {{"stg3_tou_107_20", "stg3_tou_cp_024_gba"}, {"stg3_tou_107_20", "stg3_tou_cp_024_gba"}, {"stg3_tou_re_376", "stg3_tou_cp_054_gba"}}},
    {68, 1, 1, {{"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}, {"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}, {"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}}},
    {68, 2, 2, {{"stg3_tou_107_21", "stg3_tou_cp_101_gba"}, {"stg3_tou_107_21", "stg3_tou_cp_101_gba"}, {"stg3_tou_re_377", "stg3_tou_cp_102_gba"}}},
    {0, 1, 1, {{"stg3_tou_107_22", "stg3_tou_cp_103_gba"}, {"stg3_tou_107_22", "stg3_tou_cp_103_gba"}, {"stg3_tou_re_378", "stg3_tou_cp_104_gba"}}},
};

// The fighter table for the story so far.
static inline const FighterData* GetFighters() {
    // FAKE: CompareNo never reads its object and main passes none (as in ui/hud.cpp's
    // CompareEvent): an object that is never set gives that.
    const pouch::GswEvent* event;
    if (event->CompareNo(as::string("STG3_34").c_str()) == -1) {
        return s_Fighters;
    }
    return s_FightersLater;
}

static void evt_rankingReInit() {
    rankingExit();
    rankingInit();
    as::Context::current()->done();
}

static s32 evt_tou_get_ranking() {
    as::Context::current()->done();
    s32 rank = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (!fighter.excluded) {
            if (fighter.inactive) {
                return rank;
            }
            rank++;
        }
    }
    return rank;
}

static s32 evt_tou_get_next_match() {
    s32 ids[32];
    s32 n = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (!fighter.excluded) {
            ids[n++] = fighter.id;
        }
    }
    s32 rank = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (!fighter.excluded) {
            if (fighter.inactive) {
                break;
            }
            rank++;
        }
    }
    s32 index = rank - 1;
    if (index < 0) {
        index = 1;
    }
    s32 next = ids[index];
    as::Context::current()->done();
    return next;
}

static void evt_tou_get_fighter_info(s32 index, as::string& name, as::string& btlID) {
    const FighterData& fighter = GetFighters()[index];
    name = fighter.name;
    btlID = fighter.btlID;
    as::Context::current()->done();
}

static as::string evt_tou_get_fighter_name2(s32 index) {
    as::string name = GetFighters()[index].name2;
    as::Context::current()->done();
    return name;
}

static void evt_tou_get_fighter_battle_msg(s32 index, as::string& msg1, as::string& msg2) {
    const FighterData& fighter = GetFighters()[index];
    msg1 = fighter.msg1;
    msg2 = fighter.msg2;
    as::Context::current()->done();
}

// The rank of the player: the fighters ranked above the first one out of the list.
static inline s32 GetPlayerRank() {
    s32 rank = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (!fighter.excluded) {
            if (fighter.inactive) {
                break;
            }
            rank++;
        }
    }
    return rank;
}

static as::string evt_tou_get_rule_msg2(s32 rule_id, s32 p0, s32 p1) {
    s32 index;
    for (index = 0; index < 19; index++) {
        if (s_Rules[index].ruleId == rule_id && s_Rules[index].p0 == p0 && s_Rules[index].p1 == p1) {
            break;
        }
    }
    if (index >= 19) {
        index = 0;
    }
    const char* msg;
    // FAKE: as in GetFighters.
    const pouch::GswEvent* event;
    if (event->CompareNo(as::string("STG3_34").c_str()) != -1) {
        msg = s_Rules[index].msg[2][1];
    } else if (GetPlayerRank() < 11) {
        msg = s_Rules[index].msg[1][1];
    } else {
        msg = s_Rules[index].msg[0][1];
    }
    as::Context::current()->done();
    return msg;
}

static s32 evt_tou_get_fighter_rank(s32 index) {
    s32 rank = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (fighter.excluded) {
            continue;
        }
        if (fighter.id == index) {
            break;
        }
        rank++;
    }
    as::Context::current()->done();
    return rank;
}

static void evt_tou_set_ranking_win_lose(s32 flg, s32 idx) {
    bool result;
    if (pouch::g_Switch->getGswf("GSWF_TOU_EXHIBITION_MATCH")) {
        pouch::g_Switch->setGswf("GSWF_TOU_CHECK_WIN", flg == 0);
    } else {
        if (flg == 0) {
            for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
                if (tou_main::g_Ranking.fighters[i].id == idx) {
                    tou_main::g_Ranking.fighters[i].won = pouch::g_Switch->getGswf("GSWF_TOU_CHECK_RULE_OK") || idx == 0;
                    break;
                }
            }
            result = true;
        } else {
            for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
                tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
                if (fighter.id == idx) {
                    fighter.won = false;
                    break;
                }
            }
            result = false;
        }
        pouch::g_Switch->setGswf("GSWF_TOU_CHECK_WIN", result);
        pouch::g_Switch->setGsw("GSW_TOU_WINLOSE_FIGHTER", idx);
        pouch::g_Switch->setGswf("GSWF_TOU_MATCH_RESULT_OK", true);
        tou_main::UpdateRanking();
    }
    as::Context::current()->done();
}

static void evt_tou_set_rule_result(s32 result) {
    if (!pouch::g_Switch->getGswf("GSWF_TOU_EXHIBITION_MATCH")) {
        pouch::g_Switch->setGswf("GSWF_TOU_CHECK_RULE_OK", (result >> 2) & 1);
    }
    as::Context::current()->done();
}

static void evt_tou_set_ranking_win(s32 idx) { evt_tou_set_ranking_win_lose(0, idx); }

static void evt_tou_set_ranking_lose(s32 idx) { evt_tou_set_ranking_win_lose(1, idx); }

static s32 evt_tou_get_exhibition_list_size() {
    as::Context::current()->done();
    s32 size = 0;
    // FAKE: the guard keeps the list's load out of the count's block, so the two are addressed
    // separately as in main (see docs/FAKES.md)
    if (tou_main::g_Ranking.count > 0) {
        const tou_main::Fighter* fighters = tou_main::g_Ranking.fighters;
        for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
            const tou_main::Fighter& fighter = fighters[i];
            if (!fighter.inactive && (fighter.exhibition || (fighter.won && !fighter.excluded))) {
                size++;
            }
        }
    }
    return size;
}


// The script API of namespace `tou_main`.
static as::RegisterGlobalFunction s_rankingInit("tou_main", asFUNCTION(rankingInit), "void rankingInit()");
static as::RegisterGlobalFunction s_rankingExit("tou_main", asFUNCTION(rankingExit), "void rankingExit()");
static as::RegisterGlobalFunction s_evt_rankingReInit("tou_main", asFUNCTION(evt_rankingReInit), "void evt_rankingReInit()");
static as::RegisterGlobalFunction s_evt_rankingReset("tou_main", asFUNCTION(evt_rankingReset), "void evt_rankingReset()");
static as::RegisterGlobalFunction s_evt_tou_get_ranking("tou_main", asFUNCTION(evt_tou_get_ranking), "as_s32 evt_tou_get_ranking()");
static as::RegisterGlobalFunction s_evt_tou_get_next_match("tou_main", asFUNCTION(evt_tou_get_next_match), "as_s32 evt_tou_get_next_match()");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_info("tou_main", asFUNCTION(evt_tou_get_fighter_info), "void evt_tou_get_fighter_info(as_s32 index, string& name, string& btlID)");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_name2("tou_main", asFUNCTION(evt_tou_get_fighter_name2), "string evt_tou_get_fighter_name2(as_s32 index)");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_rank("tou_main", asFUNCTION(evt_tou_get_fighter_rank), "as_s32 evt_tou_get_fighter_rank(as_s32 index)");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_battle_msg("tou_main", asFUNCTION(evt_tou_get_fighter_battle_msg), "void evt_tou_get_fighter_battle_msg(as_s32 index, string& msg1, string& msg2)");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_num("tou_main", asFUNCTION(evt_tou_get_fighter_num), "as_s32 evt_tou_get_fighter_num(as_s32 idx)");
static as::RegisterGlobalFunction s_evt_tou_get_fighter_tribe("tou_main", asFUNCTION(evt_tou_get_fighter_tribe), "void evt_tou_get_fighter_tribe(as_s32 idx, as_s32 num, string& tribe)");
static as::RegisterGlobalFunction s_evt_tou_get_rule_info("tou_main", asFUNCTION(evt_tou_get_rule_info), "void evt_tou_get_rule_info(as_s32 index, string& msg, as_s32& rule_id, as_s32& p0, as_s32& p1)");
static as::RegisterGlobalFunction s_evt_tou_get_rule_msg2("tou_main", asFUNCTION(evt_tou_get_rule_msg2), "string evt_tou_get_rule_msg2(as_s32 rule_id, as_s32 p0, as_s32 p1)");
static as::RegisterGlobalFunction s_evt_tou_set_ranking_win_lose("tou_main", asFUNCTION(evt_tou_set_ranking_win_lose), "void evt_tou_set_ranking_win_lose(as_s32 flg, as_s32 idx)");
static as::RegisterGlobalFunction s_evt_tou_set_ranking_win("tou_main", asFUNCTION(evt_tou_set_ranking_win), "void evt_tou_set_ranking_win(as_s32 idx)");
static as::RegisterGlobalFunction s_evt_tou_set_ranking_lose("tou_main", asFUNCTION(evt_tou_set_ranking_lose), "void evt_tou_set_ranking_lose(as_s32 idx)");
static as::RegisterGlobalFunction s_evt_tou_set_rule_result("tou_main", asFUNCTION(evt_tou_set_rule_result), "void evt_tou_set_rule_result(as_s32 result)");
static as::RegisterGlobalFunction s_evt_tou_get_exhibition_list_size("tou_main", asFUNCTION(evt_tou_get_exhibition_list_size), "as_s32 evt_tou_get_exhibition_list_size()");
