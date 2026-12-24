// The script namespace `dou_11`.

#include <cstdio>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
// FAKE: declares SetAnimeTable with a promise that it does not keep the address of the id it gets.
#define WLD_FLD_NANNPC_ANIME_ID_NOESCAPE
#include "wld/fld/nannpc.h"

using wld::fld::nannpc::NanNpc;

// The script's default index (the first crowd NPC).
static const s32 INDEX_DEFAULT = -250000000;

/**
 * The crowd NPC of a script index as the crowd's functions name it: the default index is passed on as it is,
 * with index 0.
 */
static inline void MakeId(wld::fld::nannpc::Id& id, s32 index) {
    if (index == INDEX_DEFAULT) {
        id.kind = INDEX_DEFAULT;
        id.name = nullptr;
    } else {
        id.kind = wld::fld::nannpc::ID_INDEX;
        id.name = reinterpret_cast<const char*>(static_cast<s64>(index));
    }
}

/**
 * MakeId, also returning the table key Find looks for (0 for the default index): the flag-and-size entries
 * build the id and the key in one test.
 */
static inline s32 MakeIdAndKey(wld::fld::nannpc::Id& id, s32 index) {
    s32 key;
    if (index == INDEX_DEFAULT) {
        id.kind = INDEX_DEFAULT;
        id.name = nullptr;
        key = 0;
    } else {
        id.kind = wld::fld::nannpc::ID_INDEX;
        id.name = reinterpret_cast<const char*>(static_cast<s64>(index));
        key = index;
    }
    return key;
}

/** The crowd NPC of a script index, which must exist. */
static NanNpc* Find(s32 index) {
    if (index == INDEX_DEFAULT) {
        index = 0;
    }
    NanNpc* table;
    s32 i = 0;
    do {
        table = wld::fld::nannpc::g_Work.table;
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", index);
    } while (std::strcmp(table[i++].name, wld::fld::nannpc::g_NameBuffer) != 0);
    return &table[i - 1];
}

/** The sailors of the crowd: the 101 NPCs of both set-ups. */
static const wld::fld::nannpc::Entry s_SuifuEntries[] = {
    {"ボロ水夫", "N_WaitA1", 0.0f},

    {"ボロ水夫", "N_WaitA1", 2.0f},

    {"ボロ水夫", "N_WaitA1", 4.0f},

    {"ボロ水夫", "N_WaitA1", 6.0f},

    {"ボロ水夫", "N_WaitA1", 8.0f},

    {"ボロ水夫", "N_WaitA1", 10.0f},

    {"ボロ水夫", "N_WaitA1", 12.0f},

    {"ボロ水夫", "N_WaitA1", 14.0f},

    {"ボロ水夫", "N_WaitA1", 16.0f},

    {"ボロ水夫", "N_WaitA1", 18.0f},

    {"ボロ水夫", "N_WaitA1", 20.0f},

    {"ボロ水夫", "N_WaitA1", 22.0f},

    {"ボロ水夫", "N_WaitA1", 24.0f},

    {"ボロ水夫", "N_WaitA1", 26.0f},

    {"ボロ水夫", "N_WaitA1", 28.0f},

    {"ボロ水夫", "N_WaitA1", 30.0f},

    {"ボロ水夫", "N_WaitA1", 32.0f},

    {"ボロ水夫", "N_WaitA1", 34.0f},

    {"ボロ水夫", "N_WaitA1", 36.0f},

    {"ボロ水夫", "N_WaitA1", 38.0f},

    {"ボロ水夫", "N_RunA1", 0.0f},

    {"ボロ水夫", "N_RunA1", 2.0f},

    {"ボロ水夫", "N_RunA1", 4.0f},

    {"ボロ水夫", "N_RunA1", 6.0f},

    {"ボロ水夫", "N_RunA1", 8.0f},

    {"ボロ水夫", "N_RunA1", 10.0f},

    {"ボロ水夫", "N_RunA1", 12.0f},

    {"ボロ水夫", "N_RunA1", 14.0f},

    {"ボロ水夫", "N_RunA1", 16.0f},

    {"ボロ水夫", "N_RunA1", 18.0f},

    {"ボロ水夫", "N_SurpriseA1", 0.0f},

    {nullptr, nullptr, 0.0f},
};

/** The sailors' motions. */
static const s16 s_SuifuAnime0[] = {
    0,
    0,
    1,
    1,
    2,
    2,
    3,
    3,
    4,
    4,
    5,
    5,
    6,
    6,
    7,
    7,
    8,
    8,
    9,
    9,
    10,
    10,
    11,
    11,
    12,
    12,
    13,
    13,
    14,
    14,
    15,
    15,
    16,
    16,
    17,
    17,
    18,
    18,
    19,
    19,
    -1,
};
static const s16 s_SuifuAnime1[] = {
    20,
    20,
    21,
    21,
    22,
    22,
    23,
    23,
    24,
    24,
    25,
    25,
    26,
    26,
    27,
    27,
    28,
    28,
    29,
    29,
    -1,
};
static const s16 s_SuifuAnime2[] = {30, -1};

/** Puts the sailors that are left behind on the map as a crowd. */
static void TorinokoSuifu_nannpc_init() {
    wld::fld::nannpc::Setup(s_SuifuEntries, nullptr, nullptr, nullptr, 101);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    as::Context::current()->done();
}

/** Makes sailor `index` of those left behind part of the crowd. */
static void TorinokoSuifu_nannpc_entry(s32 index) {
    wld::fld::nannpc::Id id;
    MakeId(id, index);
    wld::fld::nannpc::AddNpc(id);
    as::Context::current()->done();
}

/** Stops sailor `index` of those left behind from moving by itself. */
static void TorinokoSuifu_nannpc_set_func_null(s32 index) {
    wld::fld::nannpc::g_Work.table[index].update = nullptr;
    as::Context::current()->done();
}

/** Gives sailor `index` of those left behind one of three sets of animations. */
static void TorinokoSuifu_nannpc_animtbl(s32 index, s32 number) {
    // The cases jump past the declarations.
    switch (number) {
    case 0:
        wld::fld::nannpc::Id id0;
        MakeId(id0, index);
        wld::fld::nannpc::SetAnimeTable(id0, s_SuifuAnime0, -1.0f);
        break;
    case 1:
        wld::fld::nannpc::Id id1;
        MakeId(id1, index);
        wld::fld::nannpc::SetAnimeTable(id1, s_SuifuAnime1, -1.0f);
        break;
    default:
        wld::fld::nannpc::Id id2;
        MakeId(id2, index);
        wld::fld::nannpc::SetAnimeTable(id2, s_SuifuAnime2, -1.0f);
        break;
    }
    as::Context::current()->done();
}

/**
 * Makes sailor `index` of those left behind part of the crowd, without a shadow of the crowd's own, and sets
 * its size. Guess: the shadow.
 */
static void TorinokoSuifu_nannpc_entry_flag_size(s32 index) {
    wld::fld::nannpc::Id id0;
    MakeId(id0, index);
    wld::fld::nannpc::AddNpc(id0);
    wld::fld::nannpc::Id id1;
    s32 key = MakeIdAndKey(id1, index);
    wld::fld::nannpc::SetNFlag(id1, 0, 6);
    Find(key)->paper->flags &= ~1;
    wld::fld::nannpc::Id id2;
    MakeId(id2, index);
    wld::fld::nannpc::SetSize(id2, 3.0f, 2.0f);
    as::Context::current()->done();
}

/** Sets up the crowd of 101 sailors that cross over. */
static void WatarikiriSuifu_nannpc_init() {
    wld::fld::nannpc::Setup(s_SuifuEntries, nullptr, nullptr, nullptr, 101);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    wld::fld::nannpc::g_Work.subFunc = wld::fld::nannpc::Separate;
    as::Context::current()->done();
}

/** Makes sailor `index` of those that cross over part of the crowd, standing still. */
static void WatarikiriSuifu_nannpc_entry(s32 index) {
    wld::fld::nannpc::Id id0;
    MakeId(id0, index);
    wld::fld::nannpc::AddNpc(id0);
    wld::fld::nannpc::g_Work.table[index].update = nullptr;
    wld::fld::nannpc::Id id1;
    id1.kind = id0.kind;
    id1.name = id0.name;
    wld::fld::nannpc::SetAnimeTable(id1, s_SuifuAnime0, -1.0f);
    as::Context::current()->done();
}

/** Sets the flags and the size of sailor `index` of those that cross over. */
static void WatarikiriSuifu_nannpc_flag_size(s32 index) {
    wld::fld::nannpc::Id id0;
    MakeId(id0, index);
    wld::fld::nannpc::SetNFlag(id0, 0, 0xc);
    wld::fld::nannpc::Id id1;
    MakeId(id1, index);
    wld::fld::nannpc::SetSize(id1, 3.0f, 0.8f);
    as::Context::current()->done();
}

/** Makes sailor `index` of those that cross over part of the crowd, and sets its flags and size. */
static void WatarikiriSuifu_nannpc_entry_flag_size(s32 index) {
    wld::fld::nannpc::Id id0;
    MakeId(id0, index);
    wld::fld::nannpc::AddNpc(id0);
    wld::fld::nannpc::Id id1;
    s32 key = MakeIdAndKey(id1, index);
    wld::fld::nannpc::SetNFlag(id1, 0, 0xe);
    Find(key)->paper->flags &= ~1;
    wld::fld::nannpc::Id id2;
    MakeId(id2, index);
    wld::fld::nannpc::SetSize(id2, 3.0f, 2.0f);
    as::Context::current()->done();
}

/** Lets the sailors on the floating island keep apart from each other, and sets their flags and sizes. */
static void Ukishima_nannpc_subfunc_flag_size() {
    wld::fld::nannpc::g_Work.subFunc = wld::fld::nannpc::Separate;
    for (s64 i = 0; i < 94; i++) {
        wld::fld::nannpc::Id flag = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(flag, 0, 0xc);
        wld::fld::nannpc::Id size = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetSize(size, 3.0f, 0.8f);
    }
    as::Context::current()->done();
}

/** Stops the sailors from keeping apart from each other, once the wall is blown up. */
static void Bombwall_after_nannpc_set_subfunc() {
    wld::fld::nannpc::g_Work.subFunc = nullptr;
    as::Context::current()->done();
}

// Nothing reads this position. Guess: the map's base point.
// FAKE: `used` keeps its store in the static initialiser.
__attribute__((used)) static math::Vec3 s_BasePos(-40.0f, -1.5f, 0.0f);

/** The script API of namespace `dou_11`. */
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_init("dou_11", asFUNCTION(TorinokoSuifu_nannpc_init), "void TorinokoSuifu_nannpc_init()");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_entry("dou_11", asFUNCTION(TorinokoSuifu_nannpc_entry), "void TorinokoSuifu_nannpc_entry(as_s32 index)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_set_func_null("dou_11", asFUNCTION(TorinokoSuifu_nannpc_set_func_null), "void TorinokoSuifu_nannpc_set_func_null(as_s32 index)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_animtbl("dou_11", asFUNCTION(TorinokoSuifu_nannpc_animtbl), "void TorinokoSuifu_nannpc_animtbl(as_s32 index, as_s32 number)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_entry_flag_size("dou_11", asFUNCTION(TorinokoSuifu_nannpc_entry_flag_size), "void TorinokoSuifu_nannpc_entry_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_init("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_init), "void WatarikiriSuifu_nannpc_init()");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_entry("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_entry), "void WatarikiriSuifu_nannpc_entry(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_flag_size("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_flag_size), "void WatarikiriSuifu_nannpc_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_entry_flag_size("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_entry_flag_size), "void WatarikiriSuifu_nannpc_entry_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_Ukishima_nannpc_subfunc_flag_size("dou_11", asFUNCTION(Ukishima_nannpc_subfunc_flag_size), "void Ukishima_nannpc_subfunc_flag_size()");
static as::RegisterGlobalFunction s_Bombwall_after_nannpc_set_subfunc("dou_11", asFUNCTION(Bombwall_after_nannpc_set_subfunc), "void Bombwall_after_nannpc_set_subfunc()");
