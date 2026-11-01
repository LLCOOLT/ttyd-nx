// The script namespace `yuu_02`.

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

namespace yuu_02_native {
HIDDEN void putFloor();
}  // namespace yuu_02_native

using namespace yuu_02_native;
using pouch::g_PouchData;

static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuu02PlayCount;
}

static void setPlayCount(s32 v) {
    g_PouchData->yuu02PlayCount = v;
    as::Context::current()->done();
}

static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuu02Ranking[idx].rank;
    record = g_PouchData->yuu02Ranking[idx].record;
    monte = g_PouchData->yuu02Ranking[idx].monte;
    date = as::string(g_PouchData->yuu02Ranking[idx].date.c_str());
}

static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuu02Ranking[idx].rank = rank;
    g_PouchData->yuu02Ranking[idx].record = record;
    g_PouchData->yuu02Ranking[idx].monte = monte;
    g_PouchData->yuu02Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}


// The script API of namespace `yuu_02`.
static as::RegisterGlobalFunction s_getPlayCount("yuu_02", asFUNCTION(getPlayCount), "int getPlayCount()");
static as::RegisterGlobalFunction s_setPlayCount("yuu_02", asFUNCTION(setPlayCount), "void setPlayCount(int v)");
static as::RegisterGlobalFunction s_getRanking("yuu_02", asFUNCTION(getRanking), "void getRanking(int idx, int& rank, float& record, int& monte, as::string& date)");
static as::RegisterGlobalFunction s_setRanking("yuu_02", asFUNCTION(setRanking), "void setRanking(int idx, int rank, float record, int monte, as::string date)");
static as::RegisterGlobalFunction s_putFloor("yuu_02", asFUNCTION(putFloor), "void putFloor(item::Handle handle)");
