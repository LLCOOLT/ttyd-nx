// The script namespace `tou_main`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include <string.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

#include "math/random.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "script/tou_main.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/npc/npc.h"
#include "wld/res/res.h"

// FighterData::flags. Names invented. The places are those of the ranking, the champion's is 0.
const u32 FIGHTER_FLAG_MAJOR = 0x1;     // of the major league
const u32 FIGHTER_FLAG_MINOR = 0x2;     // of the minor league
const u32 FIGHTER_FLAG_CHAMPION = 0x4;  // stands above all others
const u32 FIGHTER_FLAG_PLAYER = 0x8;    // Mario
const u32 FIGHTER_FLAG_PLACE_14 = 0x100;
const u32 FIGHTER_FLAG_PLACE_18 = 0x200;
const u32 FIGHTER_FLAG_PLACE_19 = 0x400;
const u32 FIGHTER_FLAG_GATEKEEPER = 0x800;  // place 10, the last one of the major league
const u32 FIGHTER_FLAG_PLACE_1 = 0x1000;
const u32 FIGHTER_FLAG_EXHIBITION = 0x2000;  // Prince Mush

/** What the script says about a fighter (0x40 bytes). */
struct FighterData {
    u32 flags;
    const char* name;       // 0x08 (evt_tou_get_fighter_info)
    const char* name2;      // 0x10 (evt_tou_get_fighter_name2)
    const char* btlID;      // 0x18: the battle, also the tribe (evt_tou_get_fighter_tribe)
    const char* msg1;       // 0x20 (evt_tou_get_fighter_battle_msg)
    const char* msg2;       // 0x28
    const char* selectMsg;  // 0x30: the name in the member selection window
    s16 value;              // 0x38 (the points a fighter starts with)
};

/** The fighters before the event STG3_34 and from it on. */
static const FighterData s_Fighters[24] = {
    {FIGHTER_FLAG_CHAMPION, "stg3_tou_sensyu_00", "stg3_tou_sensyu2_00", "tou_champ", "stg3_tou_400_02", "stg3_tou_400_03", "Wdw_Select_Arena_Member_Type00", 250},
    {FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_PLACE_1, "stg3_tou_sensyu_01", "stg3_tou_sensyu2_01", "tou_rank_1", "stg3_tou_118_00", "stg3_tou_118_01", "Wdw_Select_Arena_Member_Type01", 200},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_02", "stg3_tou_sensyu2_02", "tou_rank_2", "stg3_tou_118_02", "stg3_tou_118_03", "Wdw_Select_Arena_Member_Type02", 180},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_03", "stg3_tou_sensyu2_03", "tou_rank_3", "stg3_tou_118_04", "stg3_tou_118_05", "Wdw_Select_Arena_Member_Type03", 170},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_04", "stg3_tou_sensyu2_04", "tou_rank_4", "stg3_tou_118_06", "stg3_tou_118_07", "Wdw_Select_Arena_Member_Type04", 160},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_05", "stg3_tou_sensyu2_05", "tou_rank_5", "stg3_tou_118_08", "stg3_tou_118_09", "Wdw_Select_Arena_Member_Type05", 150},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_06", "stg3_tou_sensyu2_06", "tou_rank_6", "stg3_tou_118_10", "stg3_tou_118_11", "Wdw_Select_Arena_Member_Type06", 140},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_07", "stg3_tou_sensyu2_07", "tou_rank_7", "stg3_tou_118_12", "stg3_tou_118_13", "Wdw_Select_Arena_Member_Type07", 130},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_08", "stg3_tou_sensyu2_08", "tou_rank_8", "stg3_tou_118_14", "stg3_tou_118_15", "Wdw_Select_Arena_Member_Type08", 120},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_sensyu_09", "stg3_tou_sensyu2_09", "tou_rank_9", "stg3_tou_118_16", "stg3_tou_118_17", "Wdw_Select_Arena_Member_Type09", 110},
    {FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_GATEKEEPER, "stg3_tou_sensyu_10", "stg3_tou_sensyu2_10", "tou_rank_10", "stg3_tou_118_18", "stg3_tou_118_19", "Wdw_Select_Arena_Member_Type10", 100},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_14, "stg3_tou_sensyu_11", "stg3_tou_sensyu2_11", "tou_rank_11", "stg3_tou_118_20", "stg3_tou_118_21", "Wdw_Select_Arena_Member_Type11", 90},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_12", "stg3_tou_sensyu2_12", "tou_rank_12", "stg3_tou_118_22", "stg3_tou_118_23", "Wdw_Select_Arena_Member_Type12", 80},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_13", "stg3_tou_sensyu2_13", "tou_rank_13", "stg3_tou_118_24", "stg3_tou_118_25", "Wdw_Select_Arena_Member_Type13", 70},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_14", "stg3_tou_sensyu2_14", "tou_rank_14", "stg3_tou_118_26", "stg3_tou_118_27", "Wdw_Select_Arena_Member_Type14", 60},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_15", "stg3_tou_sensyu2_15", "tou_rank_15", "stg3_tou_118_28", "stg3_tou_118_29", "Wdw_Select_Arena_Member_Type15", 50},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_16", "stg3_tou_sensyu2_16", "tou_rank_16", "stg3_tou_118_30", "stg3_tou_118_31", "Wdw_Select_Arena_Member_Type16", 40},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_17", "stg3_tou_sensyu2_17", "tou_rank_17", "stg3_tou_118_32", "stg3_tou_118_33", "Wdw_Select_Arena_Member_Type17", 30},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_18, "stg3_tou_sensyu_18", "stg3_tou_sensyu2_18", "tou_rank_18", "stg3_tou_118_34", "stg3_tou_118_35", "Wdw_Select_Arena_Member_Type18", 20},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_19, "stg3_tou_sensyu_19", "stg3_tou_sensyu2_19", "tou_rank_19", "stg3_tou_118_36", "stg3_tou_118_36_01", "Wdw_Select_Arena_Member_Type19", 10},
    {FIGHTER_FLAG_PLAYER, "stg3_tou_sensyu_20", "stg3_tou_sensyu2_20", "tou_rank_19", nullptr, nullptr, "Wdw_Select_Arena_Member_Type20", 0},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_21", "stg3_tou_sensyu2_21", "tou_add_1", "stg3_tou_118_36_02", "stg3_tou_118_36_03", "Wdw_Select_Arena_Member_Type21", 5},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_22", "stg3_tou_sensyu2_22", "tou_add_2", "stg3_tou_118_36_04", "stg3_tou_118_36_05", "Wdw_Select_Arena_Member_Type22", 0},
    {FIGHTER_FLAG_EXHIBITION, "stg3_tou_re_359", "stg3_tou_re_360", "tou_exhibition", "stg3_tou_princemush_14", "stg3_tou_princemush_09", "Wdw_Select_Arena_Member_Type23", 0},
};
static const FighterData s_FightersLater[24] = {
    {FIGHTER_FLAG_CHAMPION, "stg3_tou_re_315", "stg3_tou_re_338", "tou_champ", "stg3_tou_re_289", "stg3_tou_re_290", "Wdw_Select_Arena_Member_Type00", 250},
    {FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_PLACE_1, "stg3_tou_re_316", "stg3_tou_re_339", "tou_rank_1", "stg3_tou_118_00", "stg3_tou_118_01", "Wdw_Select_Arena_Member_Type01", 200},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_317", "stg3_tou_re_340", "tou_rank_2", "stg3_tou_118_02", "stg3_tou_118_03", "Wdw_Select_Arena_Member_Type02", 180},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_318", "stg3_tou_re_341", "tou_rank_3", "stg3_tou_118_04", "stg3_tou_118_05", "Wdw_Select_Arena_Member_Type03", 170},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_319", "stg3_tou_re_342", "tou_rank_4", "stg3_tou_118_06", "stg3_tou_118_07", "Wdw_Select_Arena_Member_Type04", 160},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_320", "stg3_tou_re_343", "tou_rank_5", "stg3_tou_118_08", "stg3_tou_118_09", "Wdw_Select_Arena_Member_Type05", 150},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_321", "stg3_tou_re_344", "tou_rank_6", "stg3_tou_118_10", "stg3_tou_118_11", "Wdw_Select_Arena_Member_Type06", 140},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_322", "stg3_tou_re_345", "tou_rank_7", "stg3_tou_118_12", "stg3_tou_118_13", "Wdw_Select_Arena_Member_Type07", 130},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_323", "stg3_tou_re_346", "tou_rank_8", "stg3_tou_118_14", "stg3_tou_118_15", "Wdw_Select_Arena_Member_Type08", 120},
    {FIGHTER_FLAG_MAJOR, "stg3_tou_re_324", "stg3_tou_re_347", "tou_rank_9", "stg3_tou_118_16", "stg3_tou_118_17", "Wdw_Select_Arena_Member_Type09", 110},
    {FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_GATEKEEPER, "stg3_tou_re_325", "stg3_tou_re_348", "tou_rank_10", "stg3_tou_118_18", "stg3_tou_274", "Wdw_Select_Arena_Member_Type10", 100},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_14, "stg3_tou_re_326", "stg3_tou_re_349", "tou_rank_11", "stg3_tou_118_20", "stg3_tou_118_21", "Wdw_Select_Arena_Member_Type11", 90},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_327", "stg3_tou_re_350", "tou_rank_12", "stg3_tou_118_22", "stg3_tou_118_23", "Wdw_Select_Arena_Member_Type12", 80},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_328", "stg3_tou_re_351", "tou_rank_13", "stg3_tou_118_24", "stg3_tou_118_25", "Wdw_Select_Arena_Member_Type13", 70},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_329", "stg3_tou_re_352", "tou_rank_14", "stg3_tou_118_26", "stg3_tou_118_27", "Wdw_Select_Arena_Member_Type14", 60},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_330", "stg3_tou_re_353", "tou_rank_15", "stg3_tou_118_28", "stg3_tou_118_29", "Wdw_Select_Arena_Member_Type15", 50},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_331", "stg3_tou_re_354", "tou_rank_16", "stg3_tou_118_30", "stg3_tou_118_31", "Wdw_Select_Arena_Member_Type16", 40},
    {FIGHTER_FLAG_MINOR, "stg3_tou_re_332", "stg3_tou_re_355", "tou_rank_17", "stg3_tou_118_32", "stg3_tou_118_33", "Wdw_Select_Arena_Member_Type17", 30},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_18, "stg3_tou_re_333", "stg3_tou_re_356", "tou_rank_18", "stg3_tou_118_34", "stg3_tou_118_35", "Wdw_Select_Arena_Member_Type18", 20},
    {FIGHTER_FLAG_MINOR | FIGHTER_FLAG_PLACE_19, "stg3_tou_re_334", "stg3_tou_re_357", "tou_rank_19", "stg3_tou_118_36", "stg3_tou_85", "Wdw_Select_Arena_Member_Type19", 10},
    {FIGHTER_FLAG_PLAYER, "stg3_tou_re_335", "stg3_tou_re_358", "tou_rank_19", nullptr, nullptr, "Wdw_Select_Arena_Member_Type20", 0},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_21", "stg3_tou_sensyu2_21", "tou_add_1", "stg3_tou_118_36_02", "stg3_tou_118_36_03", "Wdw_Select_Arena_Member_Type21", 5},
    {FIGHTER_FLAG_MINOR, "stg3_tou_sensyu_22", "stg3_tou_sensyu2_22", "tou_add_2", "stg3_tou_118_36_04", "stg3_tou_118_36_05", "Wdw_Select_Arena_Member_Type22", 0},
    {FIGHTER_FLAG_EXHIBITION, "stg3_tou_re_359", "stg3_tou_re_360", "tou_exhibition", "stg3_tou_princemush_14", "stg3_tou_princemush_09", "Wdw_Select_Arena_Member_Type23", 300},
};

// The leagues a match can be in, and the arena after the event STG3_34.
static const s32 LEAGUE_MINOR = 0;
static const s32 LEAGUE_MAJOR = 1;
static const s32 LEAGUE_LATER = 2;
static const s32 LEAGUE_NUM = 3;

/** The rules of s_Rules. */
static const s32 RULE_NUM = 19;

/** A match rule: what it asks for, with two parameters, and its explanation and help messages by league. */
struct Rule {
    s32 ruleId;  // wld::btl::BATTLERULETYPE_*
    s32 p0;
    s32 p1;
    const char* msg[LEAGUE_NUM][2];
};

/** The rules. Neither static nor const: the game searches the table at run time. */
Rule s_Rules[RULE_NUM] = {
    {wld::btl::BATTLERULETYPE_ALL_GET_DAMAGE_COUNT, 3, 3,
     {{"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}, {"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}, {"stg3_tou_107_01_minor", "stg3_tou_cp_000_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_GET_DAMAGE_COUNT, 5, 5,
     {{"stg3_tou_107_01", "stg3_tou_cp_010_gba"}, {"stg3_tou_107_01", "stg3_tou_cp_010_gba"}, {"stg3_tou_re_362", "stg3_tou_cp_040_gba"}}},
    {wld::btl::BATTLERULETYPE_DONT_USE_JUMP, 1, 1,
     {{"stg3_tou_107_02_minor", "stg3_tou_cp_001_gba"}, {"stg3_tou_107_02", "stg3_tou_cp_011_gba"}, {"stg3_tou_re_363", "stg3_tou_cp_041_gba"}}},
    {wld::btl::BATTLERULETYPE_DONT_USE_HAMMER, 1, 1,
     {{"stg3_tou_107_03_minor", "stg3_tou_cp_002_gba"}, {"stg3_tou_107_03", "stg3_tou_cp_012_gba"}, {"stg3_tou_re_364", "stg3_tou_cp_042_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_DONT_USE_FP, 1, 1,
     {{"stg3_tou_107_04_minor", "stg3_tou_cp_003_gba"}, {"stg3_tou_107_04", "stg3_tou_cp_013_gba"}, {"stg3_tou_re_365", "stg3_tou_cp_043_gba"}}},
    {wld::btl::BATTLERULETYPE_DONT_USE_SAC, 1, 1,
     {{"stg3_tou_107_05_minor", "stg3_tou_cp_004_gba"}, {"stg3_tou_107_05", "stg3_tou_cp_014_gba"}, {"stg3_tou_re_366", "stg3_tou_cp_044_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_DONT_USE_ITEM, 1, 1,
     {{"stg3_tou_107_06_minor", "stg3_tou_cp_005_gba"}, {"stg3_tou_107_06", "stg3_tou_cp_015_gba"}, {"stg3_tou_re_367", "stg3_tou_cp_045_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_DONT_CHANGE_PARTY, 1, 1,
     {{"stg3_tou_107_07_minor", "stg3_tou_cp_006_gba"}, {"stg3_tou_107_07", "stg3_tou_cp_016_gba"}, {"stg3_tou_re_368", "stg3_tou_cp_046_gba"}}},
    {wld::btl::BATTLERULETYPE_WIN_AT_TURN, 5, 5,
     {{"stg3_tou_107_08_minor", "stg3_tou_cp_007_gba"}, {"stg3_tou_107_08", "stg3_tou_cp_017_gba"}, {"stg3_tou_re_369", "stg3_tou_cp_047_gba"}}},
    {wld::btl::BATTLERULETYPE_USE_SAC, 1, 1,
     {{"stg3_tou_107_12_minor", "stg3_tou_cp_008_gba"}, {"stg3_tou_107_12", "stg3_tou_cp_019_gba"}, {"stg3_tou_re_371", "stg3_tou_cp_049_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_APPEAL, 1, 1,
     {{"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}, {"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}, {"stg3_tou_107_16_minor", "stg3_tou_cp_009_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_DONT_GET_DAMAGE, 20, 20,
     {{"stg3_tou_107_13", "stg3_tou_cp_020_gba"}, {"stg3_tou_107_13", "stg3_tou_cp_020_gba"}, {"stg3_tou_re_372", "stg3_tou_cp_050_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_APPEAL, 3, 3,
     {{"stg3_tou_107_16", "stg3_tou_cp_021_gba"}, {"stg3_tou_107_16", "stg3_tou_cp_021_gba"}, {"stg3_tou_re_373", "stg3_tou_cp_051_gba"}}},
    {wld::btl::BATTLERULETYPE_ALL_DONT_ATTACK_AT_TURN, 3, 3,
     {{"stg3_tou_107_17", "stg3_tou_cp_022_gba"}, {"stg3_tou_107_17", "stg3_tou_cp_022_gba"}, {"stg3_tou_re_374", "stg3_tou_cp_052_gba"}}},
    {wld::btl::BATTLERULETYPE_PARTY_DONT_ATTACK_AT_TURN, 255, 255,
     {{"stg3_tou_107_19", "stg3_tou_cp_023_gba"}, {"stg3_tou_107_19", "stg3_tou_cp_023_gba"}, {"stg3_tou_re_375", "stg3_tou_cp_053_gba"}}},
    {wld::btl::BATTLERULETYPE_MARIO_DONT_ATTACK_AT_TURN, 255, 255,
     {{"stg3_tou_107_20", "stg3_tou_cp_024_gba"}, {"stg3_tou_107_20", "stg3_tou_cp_024_gba"}, {"stg3_tou_re_376", "stg3_tou_cp_054_gba"}}},
    {wld::btl::BATTLERULETYPE_PARTY_ABILITY_COUNT, 1, 1,
     {{"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}, {"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}, {"stg3_tou_107_21_minor", "stg3_tou_cp_100_gba"}}},
    {wld::btl::BATTLERULETYPE_PARTY_ABILITY_COUNT, 2, 2,
     {{"stg3_tou_107_21", "stg3_tou_cp_101_gba"}, {"stg3_tou_107_21", "stg3_tou_cp_101_gba"}, {"stg3_tou_re_377", "stg3_tou_cp_102_gba"}}},
    {wld::btl::BATTLERULETYPE_NO_RULE, 1, 1,
     {{"stg3_tou_107_22", "stg3_tou_cp_103_gba"}, {"stg3_tou_107_22", "stg3_tou_cp_103_gba"}, {"stg3_tou_re_378", "stg3_tou_cp_104_gba"}}},
};

/** The fighter table for the story so far. */
static inline const FighterData* GetFighters() {
    // FAKE: CompareNo never reads its object and the game passes none, as in CompareEvent of ui/hud/win_main.cpp;
    // an object that is never set gives that.
    const pouch::GswEvent* event;
    if (event->CompareNo(as::string("STG3_34").c_str()) == -1) {
        return s_Fighters;
    }
    return s_FightersLater;
}

/**
 * Whether the fighter is in the member selection list: the exhibition list has the exhibition fighters and
 * the winners still counted; the other has the fighters counted, and the ones out of the ranking once the
 * arena's story allows them back.
 */
static inline bool IsListed(const tou_main::Fighter& fighter, bool exhibition) {
    if (exhibition) {
        return !fighter.inactive && (fighter.exhibition || (fighter.won && !fighter.excluded));
    }
    if (!fighter.inactive) {
        return !fighter.excluded;
    }
    switch (tou_main::GetArenaPhase()) {
    case tou_main::ARENA_PHASE_FIGHTER:
        return true;
    case tou_main::ARENA_PHASE_BEFORE:
    case tou_main::ARENA_PHASE_OVER:
    case tou_main::ARENA_PHASE_RETURNED:
        return false;
    default:
        return true;
    }
}

/** The name of fighter `index` of the ranking's list, or "". */
const char* tou_main::GetListFighterName(s32 index, bool exhibition) {
    s32 n = 0;
    // FAKE: a 64-bit counter, and a 32-bit index for the entry that was found (as in
    // GetListFighterSelectMsg).
    for (s64 i = 0; i < g_Ranking.count; i++) {
        if (IsListed(g_Ranking.fighters[i], exhibition)) {
            if (n == index) {
                return GetFighters()[g_Ranking.fighters[(u32)i].id].name;
            }
            n++;
        }
    }
    return "";
}

/** The message for choosing fighter `index` of the ranking's list, or "". */
const char* tou_main::GetListFighterSelectMsg(s32 index, bool exhibition) {
    s32 n = 0;
    // FAKE: a 64-bit counter, and a 32-bit index for the entry that was found; with one counter the index
    // would be widened before the lookup.
    for (s64 i = 0; i < g_Ranking.count; i++) {
        if (IsListed(g_Ranking.fighters[i], exhibition)) {
            if (n == index) {
                return GetFighters()[g_Ranking.fighters[(u32)i].id].selectMsg;
            }
            n++;
        }
    }
    return "";
}

/** How many fighters the ranking's list has. */
s32 tou_main::GetListFighterCount(bool exhibition) {
    s32 count = 0;
    for (s32 i = 0; i < g_Ranking.count; i++) {
        if (IsListed(g_Ranking.fighters[i], exhibition)) {
            count++;
        }
    }
    return count;
}

/** Whether fighter `index` of the ranking's list is not open yet. */
bool tou_main::IsListFighterInactive(s32 index) {
    s32 n = 0;
    for (s32 i = 0; i < g_Ranking.count; i++) {
        if (IsListed(g_Ranking.fighters[i], false)) {
            if (n == index) {
                return g_Ranking.fighters[i].inactive;
            }
            n++;
        }
    }
    return false;
}

/** The player's rank: how many fighters stand above the first one that is not open. */
s32 tou_main::GetPlayerRank() {
    s32 rank = 0;
    for (s32 i = 0; i < g_Ranking.count; i++) {
        const Fighter& fighter = g_Ranking.fighters[i];
        if (!fighter.excluded) {
            if (fighter.inactive) {
                break;
            }
            rank++;
        }
    }
    return rank;
}

// The number of fighters of the tables, and Mario's number.
static const s32 FIGHTER_NUM = 24;
static const s32 FIGHTER_MARIO = 20;

/** The number in the fighter table of fighter `index` of the exhibition list, or -1. */
s32 tou_main::GetListFighterNo(s32 index) {
    std::string name = GetListFighterName(index, true);
    // The table is chosen once without its result being used.
    GetFighters();
    for (s32 i = 0; i < FIGHTER_NUM; i++) {
        if (name == GetFighters()[i].name) {
            return i;
        }
    }
    return -1;
}

/** How far the story of the arena is (ARENA_PHASE_*). */
u32 tou_main::GetArenaPhase() {
    if (pouch::g_Switch->getGswf("GSWF_TOU_05_RE_REENTRY")) {
        return ARENA_PHASE_REENTRY;
    }
    if (pouch::g_Switch->getGswf("GSWF_TOU_RE_RETURN_GOR")) {
        return ARENA_PHASE_RETURNED;
    }
    // FAKE: CompareNo never reads its object and the game passes none, so `event` is never set.
    const pouch::GswEvent* event;
    if (static_cast<u32>(event->CompareNo(as::string("STG3_32").c_str())) < 2) {
        return ARENA_PHASE_OVER;
    }
    s32 cmp = event->CompareNo(as::string("STG3_04").c_str());
    return static_cast<u32>(cmp) < 2;  // ARENA_PHASE_FIGHTER or ARENA_PHASE_BEFORE
}

/** Marks the points as set up and who joins the ranking at this point of the story. */
// FAKE: a helper of its own: inlined, its blocks follow the tests in order; written in rankingInit they come
// after the end of the loop.
static inline void JoinLaterFighters() {
    pouch::g_Switch->setGswf("GSWF_TOU_MATCH_POINT_INIT", true);

    u32 phase = tou_main::GetArenaPhase();
    // Two teams (ナイトウイングス and ヒンニャーハンニャー) and Prince Mush, the exhibition fighter, join later.
    tou_main::g_Ranking.fighters[21].excluded = true;
    tou_main::g_Ranking.fighters[22].excluded = true;
    tou_main::g_Ranking.fighters[23].excluded = true;
    if (phase < tou_main::ARENA_PHASE_RETURNED) {
        if (pouch::g_Switch->getGswf("GSWF_TOU_RANK_EVT_12")) {
            tou_main::g_Ranking.fighters[18].excluded = true;
        }
        if (pouch::g_Switch->getGswf("GSWF_TOU_RANK_EVT_11")) {
            tou_main::g_Ranking.fighters[21].excluded = false;
            if (!pouch::g_Switch->getGswf("GSWF_TOU_MATCH_ADD_POG")) {
                tou_main::g_Ranking.fighters[21].won = true;
            }
            pouch::g_Switch->setGswf("GSWF_TOU_MATCH_ADD_POG", true);
        }
        if (pouch::g_Switch->getGswf("GSWF_TOU_RANK_EVT_3")) {
            tou_main::g_Ranking.fighters[11].excluded = true;
            tou_main::g_Ranking.fighters[22].excluded = false;
            if (!pouch::g_Switch->getGswf("GSWF_TOU_MATCH_ADD_SNAILS")) {
                tou_main::g_Ranking.fighters[22].won = true;
            }
            pouch::g_Switch->setGswf("GSWF_TOU_MATCH_ADD_SNAILS", true);
        }
    } else if (pouch::g_Switch->getGswf("GSWF_EVT_MAIL_RECEIVE_24")) {
        tou_main::g_Ranking.fighters[23].exhibition = true;
    }
}

/**
 * Fills the ranking from the save: each fighter's last result and points, and who takes part at this point
 * of the story.
 */
static void rankingInit() {
    tou_main::g_Ranking = tou_main::Ranking();
    // The table is chosen once without its result being used.
    GetFighters();
    tou_main::g_Ranking.count = FIGHTER_NUM;
    tou_main::g_Ranking.fighters =
        static_cast<tou_main::Fighter*>(g_ScriptAllocator.Allocate(FIGHTER_NUM * sizeof(tou_main::Fighter), 0x20));
    memset(tou_main::g_Ranking.fighters, 0, tou_main::g_Ranking.count * sizeof(tou_main::Fighter));
    char name[128];
    tou_main::Fighter* entry = tou_main::g_Ranking.fighters;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++, entry++) {
        tou_main::Fighter& fighter = *entry;
        fighter.won = false;
        fighter.excluded = false;
        fighter.inactive = false;
        fighter.exhibition = false;
        fighter.pad_4 = 0;
        fighter.id = i;
        std::sprintf(name, "GSWF_TOU_MATCH_WIN_R%02d", i);
        if (pouch::g_Switch->getGswf(name)) {
            fighter.won = true;
        }
        if (pouch::g_Switch->getGswf("GSWF_TOU_MATCH_POINT_INIT")) {
            std::sprintf(name, "GSW_TOU_MATCH_POINT_R%02d_%1d", fighter.id, 0);
            fighter.points[0] = pouch::g_Switch->getGsw(name);
            std::sprintf(name, "GSW_TOU_MATCH_POINT_R%02d_%1d", fighter.id, 1);
            fighter.points[1] = pouch::g_Switch->getGsw(name);
        } else {
            fighter.score = GetFighters()[fighter.id].value;
        }
        // Mario starts out of the ranking.
        if (fighter.id == FIGHTER_MARIO) {
            fighter.inactive = true;
        }
    }
    JoinLaterFighters();
    tou_main::UpdateRanking();
}

/** Writes the ranking back to the save and frees it. The log line it builds is not printed. */
static void rankingExit() {
    char name[128];
    char line[512];
    char text[128];
    const tou_main::Fighter* entry = tou_main::g_Ranking.fighters;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++, entry++) {
        const tou_main::Fighter& fighter = *entry;
        line[0] = '\0';
        std::sprintf(text, "%02d:", i);
        std::strcat(line, text);
        std::sprintf(name, "GSWF_TOU_MATCH_WIN_R%02d", fighter.id);
        bool won = fighter.won;
        std::sprintf(text, won == false ? " gswfClear[%s]" : " gswfSet[%s]", name);
        std::strcat(line, text);
        pouch::g_Switch->setGswf(name, won);
        std::sprintf(name, "GSW_TOU_MATCH_POINT_R%02d_%1d", fighter.id, 0);
        std::sprintf(text, " gswSet[%s]", name);
        std::strcat(line, text);
        std::sprintf(text, "[%3d]", fighter.points[0]);
        std::strcat(line, text);
        pouch::g_Switch->setGsw(name, fighter.points[0]);
        std::sprintf(name, "GSW_TOU_MATCH_POINT_R%02d_%1d", fighter.id, 1);
        std::sprintf(text, " gswSet[%s]", name);
        std::strcat(line, text);
        std::sprintf(text, "[%3d]", fighter.points[1]);
        std::strcat(line, text);
        pouch::g_Switch->setGsw(name, fighter.points[1]);
    }
    g_ScriptAllocator.Free(tou_main::g_Ranking.fighters);
}

// The ranking's lists: fighter indices, by group.
static const s32 RANKING_LIST_SIZE = 32;

/** Moves the entry at `from` to `to`, shifting the ones between. */
static inline void MoveEntry(s32* list, s32 from, s32 to) {
    if (from < to) {
        s32 entry = list[from];
        for (; from < to; from++) {
            list[from] = list[from + 1];
        }
        list[to] = entry;
    } else if (from > to) {
        s32 entry = list[from];
        for (; from > to; from--) {
            list[from] = list[from - 1];
        }
        list[to] = entry;
    }
}

/** The first entry with one of `flags`, or `count`. */
static inline s32 FindEntry(const s32* list, s32 count, u32 flags) {
    const FighterData* fighters = GetFighters();
    for (s32 i = 0; i < count; i++) {
        if (fighters[tou_main::g_Ranking.fighters[list[i]].id].flags & flags) {
            return i;
        }
    }
    return count;
}

/** Puts the entry with `flags` at `to`. */
static inline void PlaceEntry(s32* list, s32 count, u32 flags, s32 to) {
    s32 from = FindEntry(list, count, flags);
    if (from < count) {
        MoveEntry(list, from, to);
    }
}

/** Puts the entry with `flags` at `to`, if the list is that long. */
static inline void PlaceEntryAt(s32* list, s32 count, u32 flags, s32 to) {
    if (to < count) {
        PlaceEntry(list, count, flags, to);
    }
}

/** Sorts the ranking again after a match. */
void tou_main::UpdateRanking() {
    s32 exhibition[RANKING_LIST_SIZE];
    s32 others[RANKING_LIST_SIZE];
    s32 inactive[RANKING_LIST_SIZE];
    s32 winners[RANKING_LIST_SIZE];
    s32 excluded[RANKING_LIST_SIZE];
    s32 n;
    s32 i = 0;
    s32 exhibitionNum = 0;
    s32 otherNum = 0;
    s32 inactiveNum = 0;
    s32 winnerNum = 0;
    s32 excludedNum = 0;
    const Fighter* next = g_Ranking.fighters;
    for (; i < g_Ranking.count; i++, next++) {
        const Fighter& fighter = *next;
        if (fighter.inactive) {
            inactive[inactiveNum++] = i;
        } else if (fighter.exhibition) {
            exhibition[exhibitionNum++] = i;
        } else if (fighter.excluded) {
            excluded[excludedNum++] = i;
        } else if (fighter.won) {
            winners[winnerNum++] = i;
        } else {
            others[otherNum++] = i;
        }
    }

    // Both lists are sorted by score, the major league above the minor one, the champion on top. The
    // sort is written out twice: as a function its second `num - 1 > 0` test is merged with the first.
    if (otherNum > 0) {
        for (s32 i = 0; i < otherNum - 1; i++) {
            for (s32 j = i + 1; j < otherNum; j++) {
                if (g_Ranking.fighters[others[i]].score < g_Ranking.fighters[others[j]].score) {
                    s32 entry = others[i];
                    others[i] = others[j];
                    others[j] = entry;
                }
            }
        }
        const FighterData* fighters = GetFighters();
        for (s32 i = 0; i < otherNum - 1; i++) {
            for (s32 j = i + 1; j < otherNum; j++) {
                s32 upper = others[i];
                s32 lower = others[j];
                if ((fighters[g_Ranking.fighters[lower].id].flags & (FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_CHAMPION)) &&
                    (fighters[g_Ranking.fighters[upper].id].flags & FIGHTER_FLAG_MINOR)) {
                    others[i] = lower;
                    others[j] = upper;
                }
            }
        }
        PlaceEntry(others, otherNum, FIGHTER_FLAG_CHAMPION, 0);
        PlaceEntryAt(others, otherNum, FIGHTER_FLAG_PLACE_1, 1);
        PlaceEntryAt(others, otherNum, FIGHTER_FLAG_GATEKEEPER, 10);
        PlaceEntryAt(others, otherNum, FIGHTER_FLAG_PLACE_18, 18);
        PlaceEntryAt(others, otherNum, FIGHTER_FLAG_PLACE_19, 19);
        PlaceEntryAt(others, otherNum, FIGHTER_FLAG_PLACE_14, 14);
        // The loser of the last match goes to the bottom.
        // BUG: the list holds positions in the ranking, but the word holds a fighter's id.
        if (pouch::g_Switch->getGswf("GSWF_TOU_MATCH_RESULT_OK")) {
            s32 loser = 0;
            for (; loser < otherNum; loser++) {
                if (others[loser] == pouch::g_Switch->getGsw("GSW_TOU_WINLOSE_FIGHTER")) {
                    break;
                }
            }
            if (loser < otherNum) {
                MoveEntry(others, loser, otherNum - 1);
            }
        }
    }

    if (winnerNum > 0) {
        for (s32 i = 0; i < winnerNum - 1; i++) {
            for (s32 j = i + 1; j < winnerNum; j++) {
                if (g_Ranking.fighters[winners[i]].score < g_Ranking.fighters[winners[j]].score) {
                    s32 entry = winners[i];
                    winners[i] = winners[j];
                    winners[j] = entry;
                }
            }
        }
        const FighterData* fighters = GetFighters();
        for (s32 i = 0; i < winnerNum - 1; i++) {
            for (s32 j = i + 1; j < winnerNum; j++) {
                s32 upper = winners[i];
                s32 lower = winners[j];
                if ((fighters[g_Ranking.fighters[lower].id].flags & (FIGHTER_FLAG_MAJOR | FIGHTER_FLAG_CHAMPION)) &&
                    (fighters[g_Ranking.fighters[upper].id].flags & FIGHTER_FLAG_MINOR)) {
                    winners[i] = lower;
                    winners[j] = upper;
                }
            }
        }
        PlaceEntry(winners, winnerNum, FIGHTER_FLAG_CHAMPION, 0);
        // The gatekeeper of the major league goes right above the minor league.
        s32 gate = FindEntry(winners, winnerNum, FIGHTER_FLAG_GATEKEEPER);
        if (gate < winnerNum) {
            s32 minor = FindEntry(winners, winnerNum, FIGHTER_FLAG_MINOR);
            if (minor < winnerNum && minor >= 1) {
                MoveEntry(winners, gate, minor - 1);
            }
        }
        // The winner of the last match goes to the top.
        // BUG: a position is compared with an id, as for the loser above.
        if (pouch::g_Switch->getGswf("GSWF_TOU_MATCH_RESULT_OK")) {
            for (s32 i = 0; i < winnerNum; i++) {
                if (winners[i] == pouch::g_Switch->getGsw("GSW_TOU_WINLOSE_FIGHTER")) {
                    MoveEntry(winners, i, 0);
                    break;
                }
            }
        }
    }

    size_t size = g_Ranking.count * sizeof(Fighter);
    Fighter* sorted = static_cast<Fighter*>(mem::g_Manager->Alloc(size, 0x10, 0));
    n = 0;
    for (i = 0; i < exhibitionNum; i++) {
        sorted[n] = g_Ranking.fighters[exhibition[i]];
        n++;
    }
    for (i = 0; i < otherNum; i++) {
        sorted[n] = g_Ranking.fighters[others[i]];
        n++;
    }
    for (i = 0; i < inactiveNum; i++) {
        sorted[n] = g_Ranking.fighters[inactive[i]];
        n++;
    }
    for (i = 0; i < winnerNum; i++) {
        sorted[n] = g_Ranking.fighters[winners[i]];
        n++;
    }
    for (i = 0; i < excludedNum; i++) {
        sorted[n] = g_Ranking.fighters[excluded[i]];
        n++;
    }
    memcpy(g_Ranking.fighters, sorted, g_Ranking.count * sizeof(Fighter));
    mem::g_Manager->Free(sorted);

    s32 rank = 0;
    for (s32 i = 0; i < g_Ranking.count; i++) {
        const Fighter& fighter = g_Ranking.fighters[i];
        if (!fighter.excluded) {
            if (fighter.inactive) {
                break;
            }
            rank++;
        }
    }
    pouch::g_Switch->setGsw("GSW_TOU_MARIO_RANK", rank);
}

/** Makes the ranking anew. */
static void evt_rankingReInit() {
    rankingExit();
    rankingInit();
    as::Context::current()->done();
}

/**
 * Starts the tournament over: the belt taken back, every result and story flag of the ranking cleared, and
 * the ranking filled again.
 */
static void evt_rankingReset() {
    rankingExit();
    pouch::g_PouchData->removeItem("ITEM_KEY_CHAMPION_BELT");
    char name[128];
    for (s32 i = 0; i < 20; i++) {
        std::sprintf(name, "GSWF_TOU_MATCH_WIN_R%02d", i);
        pouch::g_Switch->setGswf(name, false);
    }
    pouch::g_Switch->setGswf("GSWF_TOU_FIGHT_KURIKURI_END", false);
    pouch::g_Switch->setGswf("GSWF_TOU_CHAMPION_OPENING", false);
    pouch::g_Switch->setGswf("GSWF_TOU_CHAMPION_WIN", false);
    pouch::g_Switch->setGswf("GSWF_TOU_CHAMPION_TRG", false);
    pouch::g_Switch->setGswf("GSWF_TOU_MATCH_POINT_INIT", false);
    pouch::g_Switch->setGswf("GSWF_TOU_MATCH_RESULT_OK", false);
    pouch::g_Switch->setGswf("GSWF_TOU_MARIO_MOMIKUCHA", false);
    rankingInit();
    as::Context::current()->done();
}

/** The battle group of the fighter `index` (its btlID), searched without an end check. */
// FAKE: always_inline: the game has the search inside each caller.
__attribute__((always_inline)) static inline const wld::btl::data::BattleGroupData* FindFighterGroup(s32 index) {
    const char* btlID = GetFighters()[index].btlID;
    fs::ElfFile* file = wld::btl::data::g_DisposRes.get() != nullptr
                            ? wld::btl::data::g_DisposRes.getAs<wld::res::ResElf>()->m_File
                            : nullptr;
    const wld::btl::data::BattleGroupData* group =
        static_cast<const wld::btl::data::BattleGroupData*>(file->getSymbol("wld::btl::data::btlgrp_tbl"));
    while (std::strcmp(group->name, btlID) != 0) {
        group++;
    }
    return group;
}

/** How many units the team of fighter `idx` has. */
static s32 evt_tou_get_fighter_num(s32 idx) {
    s32 num = FindFighterGroup(idx)->unitNum;
    as::Context::current()->done();
    return num;
}

/**
 * The kind (tribe) of the unit `num` of the fighter `idx`'s battle group: most kinds go by their own name, a
 * few battle-only kinds by their field NPC's, and an unknown one stays a Goomba.
 */
static void evt_tou_get_fighter_tribe(s32 idx, s32 num, as::string& tribe) {
    const char* kind = FindFighterGroup(idx)->units[num].kindName;
    tribe = "クリボー";
    if (std::strcmp(kind, "ヒンニャー") == 0) {
        tribe = "ヒンニャー";
    } else if (std::strcmp(kind, "ハンニャー") == 0) {
        tribe = "ハンニャー";
    } else if (std::strcmp(kind, "バサバサ") == 0) {
        tribe = "バサバサ";
    } else if (std::strcmp(kind, "クリクリ３兄弟") == 0) {
        tribe = "クリボーゴロ";
    } else if (std::strcmp(kind, "ノコノコファイター") == 0) {
        tribe = "ノコファイター";
    } else if (std::strcmp(kind, "パタパタファイター") == 0) {
        tribe = "パタファイター";
    } else if (std::strcmp(kind, "サンボ") == 0) {
        tribe = "サンボ";
    } else if (std::strcmp(kind, "ホネノコ") == 0) {
        tribe = "ホネノコ";
    } else if (std::strcmp(kind, "トゲゾー") == 0) {
        tribe = "トゲゾー";
    } else if (std::strcmp(kind, "ジュゲム") == 0) {
        tribe = "ジュゲム";
    } else if (std::strcmp(kind, "モノクロパックン") == 0) {
        tribe = "パックンフラワー（灰）";
    } else if (std::strcmp(kind, "モノクロクロクモーン") == 0) {
        tribe = "モノクロクロクモーン";
    } else if (std::strcmp(kind, "パイダース") == 0) {
        tribe = "パイダース";
    } else if (std::strcmp(kind, "ハイパーシンノスケ") == 0) {
        tribe = "ハイパーシンノスケ";
    } else if (std::strcmp(kind, "ボムへい") == 0) {
        tribe = "NPCボム兵２";
    } else if (std::strcmp(kind, "ボロドー") == 0) {
        tribe = "ボロドー";
    } else if (std::strcmp(kind, "ボロドーキング") == 0) {
        tribe = "ボロドーキング";
    } else if (std::strcmp(kind, "アイアンシンエモン") == 0) {
        tribe = "アイアンシンエモン";
    } else if (std::strcmp(kind, "アイアンシンエモン２") == 0) {
        tribe = "アイアンシンエモン2";
    } else if (std::strcmp(kind, "クリムゾントゲメット") == 0) {
        tribe = "NPCハイパートゲメット";
    } else if (std::strcmp(kind, "トゲダルマー") == 0) {
        tribe = "トゲダルマー";
    } else if (std::strcmp(kind, "ウラノコ") == 0) {
        tribe = "ウラノコ";
    } else if (std::strcmp(kind, "ウラパタ") == 0) {
        tribe = "ウラパタ";
    } else if (std::strcmp(kind, "チョロボン") == 0) {
        tribe = "チョロボン";
    } else if (std::strcmp(kind, "グリーンチョロボン") == 0) {
        tribe = "グリーンチョロボン";
    } else if (std::strcmp(kind, "フラワーチョロボン") == 0) {
        tribe = "フラワーチョロボン";
    } else if (std::strcmp(kind, "赤カメック") == 0) {
        tribe = "カメック赤";
    } else if (std::strcmp(kind, "白カメック") == 0) {
        tribe = "カメック白";
    } else if (std::strcmp(kind, "緑カメック") == 0) {
        tribe = "カメック緑空";
    } else if (std::strcmp(kind, "ダークキーパー") == 0) {
        tribe = "ダークキーパー";
    } else if (std::strcmp(kind, "ハンマーブロス") == 0) {
        tribe = "NPCハンマーブロス";
    } else if (std::strcmp(kind, "ファイアブロス") == 0) {
        tribe = "ファイアブロス";
    } else if (std::strcmp(kind, "ブーメランブロス") == 0) {
        tribe = "ブーメランブロス";
    } else if (std::strcmp(kind, "バーストワンワン") == 0) {
        tribe = "バーストワンワン";
    } else if (std::strcmp(kind, "トゲノコエース") == 0) {
        tribe = "トゲノコエース";
    } else if (std::strcmp(kind, "チャンピオン") == 0) {
        // The champion wears the belt until Mario has taken it.
        tribe = tou_main::GetPlayerRank() == 0 ? "ゴールド・ホークNPC" : "ゴールド・ホークベルト";
    } else if (std::strcmp(kind, "プリンス・マッシュ") == 0) {
        tribe = "キノシチョフ";
    }
    as::Context::current()->done();
}

/** The team name of the fighter `index`, the key of the rule weights. */
static const char* const s_TeamNames[23] = {
    "ゴールド・ホーク",
    "トゲノコエース",
    "バーストワンワン",
    "トリプルブロス",
    "ヤリクロウ",
    "レッドデビルズ",
    "チョロボン３",
    "ザ・ウラウラン",
    "ポーキングストーンズ",
    "ザ・トゲトゲン",
    "こうてつウォーリアーズ",
    "ボロドーズ",
    "ボンバーズ",
    "ハイパーズ",
    "パックンガッスン＋",
    "ジュゲムとなかまたち",
    "ボーン・ワイルダース",
    "サンボ三兄弟",
    "コウラーズ",
    "クリクリブラザーズ",
    "マリオ",
    "ナイトウイングス",
    "ヒンニャーハンニャー",
};
/** The Japanese name of team `index`, "？？" past the last one. */
static inline const char* GetTeamName(u32 index) {
    return index < 23 ? s_TeamNames[index] : "？？";
}

/** The names of the leagues (LEAGUE_*) in the rule weights. */
static const char* const s_Leagues[LEAGUE_NUM] = {"二部リーグ", "一部リーグ", "クリア後"};

/** The weights of the rules (s_Rules) a team draws from in a league (0x60 bytes). */
struct RuleWeights {
    const char* team;
    const char* league;
    s32 weights[RULE_NUM];
};
/** Neither static nor const: the game reads the weights in the draw's loop. */
RuleWeights s_RuleWeights[43] = {
    {"ゴールド・ホーク", "一部リーグ", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10}},
    {"トゲノコエース", "一部リーグ", {0, 0, 10, 0, 0, 10, 10, 10, 10, 10, 0, 10, 0, 0, 0, 0, 0, 10, 0}},
    {"バーストワンワン", "一部リーグ", {0, 0, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0, 0, 0, 10, 0, 10, 0}},
    {"トリプルブロス", "一部リーグ", {0, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 10, 0, 0, 10, 0, 10, 0}},
    {"ヤリクロウ", "一部リーグ", {0, 0, 10, 0, 0, 0, 10, 10, 10, 10, 0, 10, 0, 0, 0, 0, 0, 10, 0}},
    {"レッドデビルズ", "一部リーグ", {0, 5, 0, 5, 0, 10, 10, 10, 10, 10, 0, 10, 5, 0, 5, 5, 0, 5, 0}},
    {"チョロボン３", "一部リーグ", {0, 5, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 5, 5, 10, 0, 5, 0}},
    {"ザ・ウラウラン", "一部リーグ", {0, 5, 0, 0, 0, 0, 10, 10, 10, 10, 0, 10, 5, 0, 0, 0, 0, 5, 0}},
    {"ポーキングストーンズ", "一部リーグ", {0, 10, 10, 0, 10, 10, 0, 10, 10, 10, 0, 10, 10, 10, 10, 0, 0, 5, 0}},
    {"ザ・トゲトゲン", "一部リーグ", {0, 5, 10, 0, 5, 0, 10, 10, 10, 10, 0, 10, 10, 5, 10, 0, 0, 5, 0}},
    {"こうてつウォーリアーズ", "二部リーグ", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"こうてつウォーリアーズ", "二部リーグ", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ボンバーズ", "二部リーグ", {10, 0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ハイパーズ", "二部リーグ", {0, 0, 10, 10, 10, 10, 0, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"パックンガッスン＋", "二部リーグ", {10, 0, 0, 0, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ボロドーズ", "二部リーグ", {10, 0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ジュゲムとなかまたち", "二部リーグ", {0, 0, 0, 0, 10, 10, 0, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ボーン・ワイルダース", "二部リーグ", {10, 0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"サンボ三兄弟", "二部リーグ", {10, 0, 10, 0, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"コウラーズ", "二部リーグ", {10, 0, 0, 0, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"クリクリブラザーズ", "二部リーグ", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ナイトウイングス", "二部リーグ", {10, 0, 0, 5, 10, 5, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ヒンニャーハンニャー", "二部リーグ", {10, 0, 10, 0, 10, 10, 10, 10, 10, 10, 10, 0, 0, 0, 0, 0, 10, 0, 0}},
    {"ゴールド・ホーク", "クリア後", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10}},
    {"トゲノコエース", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"バーストワンワン", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"トリプルブロス", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"ヤリクロウ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"レッドデビルズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"チョロボン３", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"ザ・ウラウラン", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"ポーキングストーンズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"ザ・トゲトゲン", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 10, 0}},
    {"こうてつウォーリアーズ", "クリア後", {0, 10, 10, 10, 0, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"ボンバーズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"ハイパーズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"パックンガッスン＋", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"ボロドーズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"ジュゲムとなかまたち", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"ボーン・ワイルダース", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"サンボ三兄弟", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"コウラーズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
    {"クリクリブラザーズ", "クリア後", {0, 10, 10, 10, 10, 10, 10, 10, 10, 10, 0, 0, 10, 0, 0, 0, 0, 10, 0}},
};

// The rule of an exhibition match: s_Rules[18].
static const s32 RULE_EXHIBITION = 18;
// The rules remembered (GSW_TOU_RULE_HISTORY_%02d), the last one drawn first.
static const s32 RULE_HISTORY_NUM = 20;

/** The sum of a team's rule weights. */
// FAKE: a function of its own, so that its loop is written out before it is inlined; the sum is then added up
// in the game's order.
static inline s32 GetRuleWeightTotal(const s32* weights) {
    s32 total = 0;
    for (s32 i = 0; i < RULE_NUM; i++) {
        total += weights[i];
    }
    return total;
}

/**
 * Draws the rule of the next match against the team `index` by the team's weights in the league, drawing
 * again (up to 100 times) a rule drawn lately with a chance that is the smaller the more recently it was
 * drawn. Gives the rule's explanation message, id and parameters.
 */
static void evt_tou_get_rule_info(s32 index, as::string& msg, s32& rule_id, s32& p0, s32& p1) {
    s32 league;
    // FAKE: CompareNo never reads its object and the game passes none, so `event` is never set.
    const pouch::GswEvent* event;
    if (event->CompareNo(as::string("STG3_34").c_str()) == -1) {
        league = tou_main::GetPlayerRank() < 11;  // LEAGUE_MAJOR or LEAGUE_MINOR
    } else {
        league = LEAGUE_LATER;
    }
    const Rule* rule;
    if (pouch::g_Switch->getGswf("GSWF_TOU_EXHIBITION_MATCH")) {
        rule = &s_Rules[RULE_EXHIBITION];
    } else {
        const char* team = GetTeamName(index);
        const char* leagueName = s_Leagues[league];
        s32 entry = -1;
        for (s32 i = 0; i < 43; i++) {
            if (std::strcmp(team, s_RuleWeights[i].team) == 0 &&
                std::strcmp(leagueName, s_RuleWeights[i].league) == 0) {
                entry = i;
                break;
            }
        }
        // The Iron Clefts' second table once Yoshi has joined.
        if (std::strcmp(team, "こうてつウォーリアーズ") == 0 && std::strcmp(leagueName, "二部リーグ") == 0) {
            entry += pouch::g_PouchData->party[pouch::PARTY_YOSHI].joined;
        }
        if (entry < 0) {
            entry = 0;
        }
        const s32* weights = s_RuleWeights[entry].weights;
        // With a single possible rule there is no point in drawing again.
        s32 choices = 0;
        for (s32 i = 0; i < RULE_NUM; i++) {
            if (weights[i] != 0) {
                choices++;
            }
        }
        s32 tries = choices < 2 ? 1 : 100;

        if (!pouch::g_Switch->getGswf("GSWF_TOU_RULE_HISTORY_INIT")) {
            for (s32 i = 0; i < RULE_HISTORY_NUM; i++) {
                char name[128];
                std::sprintf(name, "GSW_TOU_RULE_HISTORY_%02d", i);
                pouch::g_Switch->setGsw(name, RULE_NUM);  // no rule
            }
            pouch::g_Switch->setGswf("GSWF_TOU_RULE_HISTORY_INIT", true);
        }

        s32 total = GetRuleWeightTotal(weights);
        s32 drawn = 0;
        for (s32 n = 0; n < tries; n++) {
            s32 pick = 0;
            if (total != 0) {
                pick = math::Randi(std::abs(total) - 1);
            }
            s32 sum = 0;
            for (drawn = 0; drawn < RULE_NUM; drawn++) {
                sum += weights[drawn];
                if (pick < sum) {
                    break;
                }
            }
            if (drawn >= RULE_NUM) {
                drawn = math::Randi(999) < 500 ? 2 : 3;
            }
            f32 chance = math::Randf(1.0f);
            f32 keep = 1.0f;
            for (s32 i = 0; i < RULE_HISTORY_NUM; i++) {
                char name[128];
                std::sprintf(name, "GSW_TOU_RULE_HISTORY_%02d", i);
                if (pouch::g_Switch->getGsw(name) == drawn) {
                    f32 rate = IntplValue(0.1f, 1.0f, 11, i, RULE_HISTORY_NUM, false);
                    if (rate > 1.0f) {
                        rate = 1.0f;
                    }
                    keep *= i != 0 ? rate : 0.0f;
                }
            }
            if (chance < keep) {
                // At rank 3 the rules 15 to 17 wait for the poisoned cake.
                if (tou_main::GetPlayerRank() != 3 || pouch::g_Switch->getGswf("GSWF_TOU_08_DOKU_CAKE") ||
                    static_cast<u32>(drawn - 15) > 2) {
                    break;
                }
            }
        }
        for (s32 i = RULE_HISTORY_NUM - 2; i >= 0; i--) {
            char name[128];
            std::sprintf(name, "GSW_TOU_RULE_HISTORY_%02d", i);
            s32 past = pouch::g_Switch->getGsw(name);
            std::sprintf(name, "GSW_TOU_RULE_HISTORY_%02d", i + 1);
            pouch::g_Switch->setGsw(name, past);
        }
        {
            char name[128];
            std::sprintf(name, "GSW_TOU_RULE_HISTORY_%02d", 0);
            pouch::g_Switch->setGsw(name, drawn);
        }
        rule = &s_Rules[drawn];
    }
    rule_id = rule->ruleId;
    p0 = rule->p0;
    p1 = rule->p1;
    switch (league) {
    case LEAGUE_MINOR:
        msg = rule->msg[LEAGUE_MINOR][0];
        break;
    case LEAGUE_MAJOR:
        msg = rule->msg[LEAGUE_MAJOR][0];
        break;
    default:
        msg = rule->msg[LEAGUE_LATER][0];
        break;
    }
    as::Context::current()->done();
}

/** The player's rank. */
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

/** The number of the fighter the next match is against. */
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
    s32 next;
    if (rank - 1 < 0) {
        next = ids[1];
    } else {
        next = ids[rank - 1];
    }
    as::Context::current()->done();
    return next;
}

/** The name and the battle of fighter `index`. */
static void evt_tou_get_fighter_info(s32 index, as::string& name, as::string& btlID) {
    const FighterData& fighter = GetFighters()[index];
    name = fighter.name;
    btlID = fighter.btlID;
    as::Context::current()->done();
}

/** The second name of fighter `index`. */
static as::string evt_tou_get_fighter_name2(s32 index) {
    as::string name = GetFighters()[index].name2;
    as::Context::current()->done();
    return name;
}

/** The two messages fighter `index` says at a match. */
static void evt_tou_get_fighter_battle_msg(s32 index, as::string& msg1, as::string& msg2) {
    const FighterData& fighter = GetFighters()[index];
    msg1 = fighter.msg1;
    msg2 = fighter.msg2;
    as::Context::current()->done();
}

/** The message that tells the rule `rule_id` with its two numbers. */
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
    // FAKE: CompareNo never reads its object and the game passes none, so `event` is never set.
    const pouch::GswEvent* event;
    if (event->CompareNo(as::string("STG3_34").c_str()) != -1) {
        msg = s_Rules[index].msg[2][1];
    } else if (!(tou_main::GetPlayerRank() < 11)) {
        msg = s_Rules[index].msg[0][1];
    } else {
        msg = s_Rules[index].msg[1][1];
    }
    as::Context::current()->done();
    return msg;
}

/** The rank of fighter `index`. */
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

/** Notes how the match against fighter `idx` ended; `flg` 0 is a win. */
static void evt_tou_set_ranking_win_lose(s32 flg, s32 idx) {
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
            pouch::g_Switch->setGswf("GSWF_TOU_CHECK_WIN", true);
        } else {
            for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
                tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
                if (fighter.id == idx) {
                    fighter.won = false;
                    break;
                }
            }
            pouch::g_Switch->setGswf("GSWF_TOU_CHECK_WIN", false);
        }
        pouch::g_Switch->setGsw("GSW_TOU_WINLOSE_FIGHTER", idx);
        pouch::g_Switch->setGswf("GSWF_TOU_MATCH_RESULT_OK", true);
        tou_main::UpdateRanking();
    }
    as::Context::current()->done();
}

/** Notes whether the rule of the match was kept. Exhibition matches have none. */
static void evt_tou_set_rule_result(s32 result) {
    if (!pouch::g_Switch->getGswf("GSWF_TOU_EXHIBITION_MATCH")) {
        pouch::g_Switch->setGswf("GSWF_TOU_CHECK_RULE_OK", (result >> 2) & 1);
    }
    as::Context::current()->done();
}

/** Notes that the fighter `idx` won the last match. */
static void evt_tou_set_ranking_win(s32 idx) { evt_tou_set_ranking_win_lose(0, idx); }

/** Notes that the fighter `idx` lost the last match. */
static void evt_tou_set_ranking_lose(s32 idx) { evt_tou_set_ranking_win_lose(1, idx); }

/** How many fighters can be met in an exhibition match. */
static s32 evt_tou_get_exhibition_list_size() {
    as::Context::current()->done();
    s32 size = 0;
    // FAKE: the guard keeps the list's load out of the count's block, so the two are addressed
    // separately as in the game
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

/** The script API of namespace `tou_main`. */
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
