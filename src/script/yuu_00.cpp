// The script namespace `yuu_00`: the play count and ranking of a yuu minigame.

#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"

using pouch::g_PouchData;

/** How often the casino game yuu_00 was played. */
static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuugijouWork.yuu00PlayCount;
}

/** Sets how often the casino game yuu_00 was played. */
static void setPlayCount(s32 v) {
    g_PouchData->yuugijouWork.yuu00PlayCount = v;
    as::Context::current()->done();
}

/** Entry `idx` of the game's ranking: rank, record, casino medals and the date. */
static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuugijouWork.yuu00Ranking[idx].rank;
    record = g_PouchData->yuugijouWork.yuu00Ranking[idx].record;
    monte = g_PouchData->yuugijouWork.yuu00Ranking[idx].monte;
    date = as::string(g_PouchData->yuugijouWork.yuu00Ranking[idx].date.c_str());
}

/** Writes entry `idx` of the game's ranking. */
static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuugijouWork.yuu00Ranking[idx].rank = rank;
    g_PouchData->yuugijouWork.yuu00Ranking[idx].record = record;
    g_PouchData->yuugijouWork.yuu00Ranking[idx].monte = monte;
    g_PouchData->yuugijouWork.yuu00Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}

/** The script API of namespace `yuu_00`. */
static as::RegisterGlobalFunction s_getPlayCount("yuu_00", asFUNCTION(getPlayCount), "int getPlayCount()");
static as::RegisterGlobalFunction s_setPlayCount("yuu_00", asFUNCTION(setPlayCount), "void setPlayCount(int v)");
static as::RegisterGlobalFunction s_getRanking("yuu_00", asFUNCTION(getRanking), "void getRanking(int idx, int& rank, float& record, int& monte, as::string& date)");
static as::RegisterGlobalFunction s_setRanking("yuu_00", asFUNCTION(setRanking), "void setRanking(int idx, int rank, float record, int monte, as::string date)");
