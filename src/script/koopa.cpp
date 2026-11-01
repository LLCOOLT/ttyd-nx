// The script namespace `koopa`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/npc/npc.h"
#include "pouch/pouch.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace koopa_native {
HIDDEN void MobjBreakReaction();
}  // namespace koopa_native

using namespace koopa_native;
using pouch::g_PouchData;


static s32 GetCoin() {
    as::Context::current()->done();
    return g_PouchData->koopaCoin;
}

// Adds `num` coins; the count wraps at 100.
static bool AddCoin(u32 num) {
    as::Context::current()->done();
    u8 coin = g_PouchData->koopaCoin + num;
    if (coin >= 100) {
        coin -= 100;
    }
    g_PouchData->koopaCoin = coin;
    return false;
}

static void SetCoin(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaCoin = num;
}

static s32 GetScore() {
    as::Context::current()->done();
    return g_PouchData->koopaScore;
}

// Scores the koopa `handle` defeated: 300 points, on top of at most 10000.
static void AddScore(wld::fld::npc::NpcHandle handle) {
    as::Context::current()->done();
    u32 score = g_PouchData->koopaScore;
    if (score >= 10000) {
        score = 10000;
    }
    g_PouchData->koopaScore = score + 300;
}

static void SetScore(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaScore = num;
}


// The script API of namespace `koopa`.
static as::RegisterGlobalFunction s_GetCoin("koopa", asFUNCTION(GetCoin), "int GetCoin()");
static as::RegisterGlobalFunction s_AddCoin("koopa", asFUNCTION(AddCoin), "bool AddCoin(u32 num)");
static as::RegisterGlobalFunction s_SetCoin("koopa", asFUNCTION(SetCoin), "void SetCoin(u32 num)");
static as::RegisterGlobalFunction s_GetScore("koopa", asFUNCTION(GetScore), "int GetScore()");
static as::RegisterGlobalFunction s_AddScore("koopa", asFUNCTION(AddScore), "void AddScore(npc::Handle handle)");
static as::RegisterGlobalFunction s_SetScore("koopa", asFUNCTION(SetScore), "void SetScore(u32 num)");
static as::RegisterGlobalFunction s_MobjBreakReaction("koopa", asFUNCTION(MobjBreakReaction), "void MobjBreakReaction(mobj::Handle break_mobj, string func)");
