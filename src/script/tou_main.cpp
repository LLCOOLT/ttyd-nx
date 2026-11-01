// The script namespace `tou_main`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace tou_main_native {
HIDDEN void rankingInit();
HIDDEN void rankingExit();
HIDDEN void evt_rankingReInit();
HIDDEN void evt_rankingReset();
HIDDEN void evt_tou_get_ranking();
HIDDEN void evt_tou_get_next_match();
HIDDEN void evt_tou_get_fighter_info();
HIDDEN void evt_tou_get_fighter_name2();
HIDDEN void evt_tou_get_fighter_rank();
HIDDEN void evt_tou_get_fighter_battle_msg();
HIDDEN void evt_tou_get_fighter_num();
HIDDEN void evt_tou_get_fighter_tribe();
HIDDEN void evt_tou_get_rule_info();
HIDDEN void evt_tou_get_rule_msg2();
HIDDEN void evt_tou_set_ranking_win_lose();
HIDDEN void evt_tou_set_ranking_win();
HIDDEN void evt_tou_set_ranking_lose();
HIDDEN void evt_tou_set_rule_result();
HIDDEN void evt_tou_get_exhibition_list_size();
}  // namespace tou_main_native

using namespace tou_main_native;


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
