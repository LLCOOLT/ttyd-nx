// The script namespace `yuu_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "pouch/pouch.h"
#include <string>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace yuu_03_native {
HIDDEN void evt_ext_entry();
HIDDEN void setPlaying();
HIDDEN void restart();
HIDDEN void setFanName();
HIDDEN void setFanPow();
HIDDEN void setRunner();
HIDDEN void setAIpattern();
}  // namespace yuu_03_native

using namespace yuu_03_native;
using pouch::g_PouchData;


namespace yuu_03 {

// The race (0x7102608720). Hidden: the race's update, not decompiled yet, is in this file in main.
struct Race {
    bool m_Playing;   // setPlaying
    bool m_Finished;  // setFinish
    u8 pad_2[0x10 - 0x2];
    s32 m_Ranking;     // the final place (getRanking)
    s32 m_NowRanking;  // the place during the race (getNowRanking)
};

extern __attribute__((visibility("hidden"))) Race g_Race;

}  // namespace yuu_03

static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuu03PlayCount;
}

static void setPlayCount(s32 v) {
    g_PouchData->yuu03PlayCount = v;
    as::Context::current()->done();
}

static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuu03Ranking[idx].rank;
    record = g_PouchData->yuu03Ranking[idx].record;
    monte = g_PouchData->yuu03Ranking[idx].monte;
    date = as::string(g_PouchData->yuu03Ranking[idx].date.c_str());
}

static s32 getRanking() { return yuu_03::g_Race.m_Ranking; }

static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuu03Ranking[idx].rank = rank;
    g_PouchData->yuu03Ranking[idx].record = record;
    g_PouchData->yuu03Ranking[idx].monte = monte;
    g_PouchData->yuu03Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}

static s32 getNowRanking() { return yuu_03::g_Race.m_NowRanking; }

static void setFinish() {
    yuu_03::g_Race.m_Finished = true;
    as::Context::current()->done();
}

const s32 SENSYU_NUM = 700;  // 0x7100d4fcd8
const s32 EXT_NUM = 700;  // 0x7100d4fcdc

// The script API of namespace `yuu_03`.
static as::RegisterGlobalProperty s_SENSYU_NUM("yuu_03", "as_s32 SENSYU_NUM", &SENSYU_NUM);
static as::RegisterGlobalProperty s_EXT_NUM("yuu_03", "as_s32 EXT_NUM", &EXT_NUM);
static as::RegisterGlobalFunction s_evt_ext_entry("yuu_03", asFUNCTION(evt_ext_entry), "void evt_ext_entry()");
static as::RegisterGlobalFunction s_getPlayCount("yuu_03", asFUNCTION(getPlayCount), "int getPlayCount()");
static as::RegisterGlobalFunction s_setPlayCount("yuu_03", asFUNCTION(setPlayCount), "void setPlayCount(int v)");
static as::RegisterGlobalFunction s_getRanking("yuu_03", asFUNCTIONPR(getRanking, (s32, s32&, f32&, s32&, as::string&), void), "void getRanking(int idx, int& rank, float& record, int& monte, as::string& date)");
static as::RegisterGlobalFunction s_getRanking2("yuu_03", asFUNCTIONPR(getRanking, (), s32), "int getRanking(void)");
static as::RegisterGlobalFunction s_setRanking("yuu_03", asFUNCTION(setRanking), "void setRanking(int idx, int rank, float record, int monte, as::string date)");
static as::RegisterGlobalFunction s_getNowRanking("yuu_03", asFUNCTION(getNowRanking), "int getNowRanking(void)");
static as::RegisterGlobalFunction s_setPlaying("yuu_03", asFUNCTION(setPlaying), "void setPlaying(bool v)");
static as::RegisterGlobalFunction s_setFinish("yuu_03", asFUNCTION(setFinish), "void setFinish()");
static as::RegisterGlobalFunction s_restart("yuu_03", asFUNCTION(restart), "void restart()");
static as::RegisterGlobalFunction s_setFanName("yuu_03", asFUNCTION(setFanName), "void setFanName(as::string fanName)");
static as::RegisterGlobalFunction s_setFanPow("yuu_03", asFUNCTION(setFanPow), "void setFanPow(as::string fanName, float v)");
static as::RegisterGlobalFunction s_setRunner("yuu_03", asFUNCTION(setRunner), "void setRunner(int kino, int chu, int bom, int l, int n, int j)");
static as::RegisterGlobalFunction s_setAIpattern("yuu_03", asFUNCTION(setAIpattern), "void setAIpattern(as::string pattern)");
