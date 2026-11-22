// The script namespace `tou_main`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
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
HIDDEN void evt_tou_get_fighter_info();
HIDDEN void evt_tou_get_fighter_name2();
HIDDEN void evt_tou_get_fighter_battle_msg();
HIDDEN void evt_tou_get_fighter_num();
HIDDEN void evt_tou_get_fighter_tribe();
HIDDEN void evt_tou_get_rule_info();
HIDDEN void evt_tou_get_rule_msg2();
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
