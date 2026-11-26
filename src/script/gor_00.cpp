// The script namespace `gor_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_00_native {
HIDDEN void gundan1000tai_circle_pos_func();
HIDDEN void gundan1000tai_init();
HIDDEN void gundan1000tai_areacheck();
}  // namespace gor_00_native

using namespace gor_00_native;

namespace gor_00 {

// The behaviours of the crowd NPCs (not decompiled yet; hidden: they are in this file in main):
// the charging minions (0x7100671d90) and the sailors walking away (0x7100672e00).
HIDDEN void updateGundanNpc(wld::fld::nannpc::NanNpc* npc);
HIDDEN void updateSuifuAwayNpc(wld::fld::nannpc::NanNpc* npc);

}  // namespace gor_00

// The crowd of minions (0x7100edb1c0) and of sailors (0x7100edb508).
static const wld::fld::nannpc::Entry s_GundanEntries[] = {
    {"軍団ザコ敵", "N_WaitA1", 0.0f},
    {"軍団ザコ敵", "N_WaitA1", 2.0f},
    {"軍団ザコ敵", "N_WaitA1", 4.0f},
    {"軍団ザコ敵", "N_WaitA1", 6.0f},
    {"軍団ザコ敵", "N_WaitA1", 8.0f},
    {"軍団ザコ敵", "N_WaitA1", 10.0f},
    {"軍団ザコ敵", "N_WaitA1", 12.0f},
    {"軍団ザコ敵", "N_WaitA1", 14.0f},
    {"軍団ザコ敵", "N_WaitA1", 16.0f},
    {"軍団ザコ敵", "N_WaitA1", 18.0f},
    {"軍団ザコ敵", "N_WaitA1", 20.0f},
    {"軍団ザコ敵", "N_WaitA1", 22.0f},
    {"軍団ザコ敵", "N_WaitA1", 24.0f},
    {"軍団ザコ敵", "N_WaitA1", 26.0f},
    {"軍団ザコ敵", "N_WaitA1", 28.0f},
    {"軍団ザコ敵", "N_WaitA1", 30.0f},
    {"軍団ザコ敵", "N_WaitA1", 32.0f},
    {"軍団ザコ敵", "N_WaitA1", 34.0f},
    {"軍団ザコ敵", "N_WaitA1", 36.0f},
    {"軍団ザコ敵", "N_WaitA1", 38.0f},
    {"軍団ザコ敵", "N_RunA1", 0.0f},
    {"軍団ザコ敵", "N_RunA1", 2.0f},
    {"軍団ザコ敵", "N_RunA1", 4.0f},
    {"軍団ザコ敵", "N_RunA1", 6.0f},
    {"軍団ザコ敵", "N_RunA1", 8.0f},
    {"軍団ザコ敵", "N_RunA1", 10.0f},
    {"軍団ザコ敵", "N_RunA1", 12.0f},
    {"軍団ザコ敵", "N_RunA1", 14.0f},
    {"軍団ザコ敵", "N_RunA1", 16.0f},
    {"軍団ザコ敵", "N_RunA1", 18.0f},
    {"軍団ザコ敵", "N_RunA1", 20.0f},
    {"軍団ザコ敵", "N_RunA1", 22.0f},
    {"軍団ザコ敵", "N_RunA1", 24.0f},
    {"軍団ザコ敵", "N_RunA1", 26.0f},
    {nullptr, nullptr, 0.0f},
};
static const wld::fld::nannpc::Entry s_SuifuEntries[] = {
    {"ボロ水夫", "N_WaitA1", 0.0f},
    {"ボロ水夫", "N_WaitA1", 8.0f},
    {"ボロ水夫", "N_WaitA1", 16.0f},
    {"ボロ水夫", "N_WaitA1", 24.0f},
    {"ボロ水夫", "N_WaitA1", 32.0f},
    {"ボロ水夫", "N_WaitA1", 40.0f},
    {"ボロ水夫", "N_WaitA1", 48.0f},
    {"ボロ水夫", "N_WaitA1", 56.0f},
    {"ボロ水夫", "N_WaitA1", 64.0f},
    {"ボロ水夫", "N_WaitA1", 72.0f},
    {"ボロ水夫", "N_WaitA1", 80.0f},
    {"ボロ水夫", "N_WaitA1", 88.0f},
    {"ボロ水夫", "N_WaitA1", 96.0f},
    {"ボロ水夫", "N_WaitA1", 104.0f},
    {"ボロ水夫", "N_WaitA1", 112.0f},
    {"ボロ水夫", "N_WaitA1", 120.0f},
    {"ボロ水夫", "N_WaitA1", 128.0f},
    {"ボロ水夫", "N_WaitA1", 136.0f},
    {"ボロ水夫", "N_WaitA1", 144.0f},
    {"ボロ水夫", "N_WaitA1", 152.0f},
    {"ボロ水夫", "N_RunA1", 0.0f},
    {"ボロ水夫", "N_RunA1", 1.0f},
    {"ボロ水夫", "N_RunA1", 2.0f},
    {"ボロ水夫", "N_RunA1", 3.0f},
    {"ボロ水夫", "N_RunA1", 4.0f},
    {"ボロ水夫", "N_RunA1", 5.0f},
    {"ボロ水夫", "N_RunA1", 6.0f},
    {"ボロ水夫", "N_RunA1", 7.0f},
    {"ボロ水夫", "N_RunA1", 8.0f},
    {"ボロ水夫", "N_RunA1", 9.0f},
    {"ボロ水夫", "N_RunA1", 10.0f},
    {"ボロ水夫", "N_RunA1", 11.0f},
    {"ボロ水夫", "N_RunA1", 12.0f},
    {"ボロ水夫", "N_RunA1", 13.0f},
    {"ボロ水夫", "N_RunA1", 14.0f},
    {"ボロ水夫", "N_RunA1", 15.0f},
    {"ボロ水夫", "N_RunA1", 16.0f},
    {"ボロ水夫", "N_RunA1", 17.0f},
    {"ボロ水夫", "N_RunA1", 18.0f},
    {"ボロ水夫", "N_RunA1", 19.0f},
    {"ボロ水夫裏", "N_RunA1", 0.0f},
    {"ボロ水夫裏", "N_RunA1", 1.0f},
    {"ボロ水夫裏", "N_RunA1", 2.0f},
    {"ボロ水夫裏", "N_RunA1", 3.0f},
    {"ボロ水夫裏", "N_RunA1", 4.0f},
    {"ボロ水夫裏", "N_RunA1", 5.0f},
    {"ボロ水夫裏", "N_RunA1", 6.0f},
    {"ボロ水夫裏", "N_RunA1", 7.0f},
    {"ボロ水夫裏", "N_RunA1", 8.0f},
    {"ボロ水夫裏", "N_RunA1", 9.0f},
    {"ボロ水夫裏", "N_RunA1", 10.0f},
    {"ボロ水夫裏", "N_RunA1", 11.0f},
    {"ボロ水夫裏", "N_RunA1", 12.0f},
    {"ボロ水夫裏", "N_RunA1", 13.0f},
    {"ボロ水夫裏", "N_RunA1", 14.0f},
    {"ボロ水夫裏", "N_RunA1", 15.0f},
    {"ボロ水夫裏", "N_RunA1", 16.0f},
    {"ボロ水夫裏", "N_RunA1", 17.0f},
    {"ボロ水夫裏", "N_RunA1", 18.0f},
    {"ボロ水夫裏", "N_RunA1", 19.0f},
    {nullptr, nullptr, 0.0f},
};

static void gundan1000tai_nannpc_init() {
    wld::fld::nannpc::Setup(s_GundanEntries, nullptr, nullptr, nullptr, 400);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    as::Context::current()->done();
}

// The motions of the minions waiting (0x7100edb0ca): four NPCs each.
static const s16 s_GundanWaitAnime[] = {
    0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
    4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7,
    8, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 11, 11, 11, 11,
    12, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15,
    16, 16, 16, 16, 17, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19,
    -1,
};

// Places the 400 minions.
static s32 gundan1000tai_setup() {
    for (s64 i = 0; i < 400; i++) {
        wld::fld::nannpc::Id add = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(add);
        wld::fld::nannpc::Id anime = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetAnimeTable(anime, s_GundanWaitAnime, -1.0f);
        wld::fld::nannpc::Id flag = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(flag, 0, 0xc);
        wld::fld::nannpc::Id size = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetSize(size, 3.0f, 0.5f);
    }
    as::Context::current()->done();
    return 400;
}

static void gundan1000tai_totsugeki() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = gor_00::updateGundanNpc;
        npc->mode = 0;
    }
    as::Context::current()->done();
}

static void gundan1000tai_totsuend() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::g_Work.table[i].work[1] = 1;
    }
    as::Context::current()->done();
}

// Pushes apart the minions that stand on top of each other: of two closer than 2.5 across and
// 0.1 in depth, the one with the smaller z moves 0.15 further along -z.
static void gundan1000tai_hosei() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        for (s32 j = 0; j < wld::fld::nannpc::g_Work.tableSize; j++) {
            if (j == i) {
                continue;
            }
            math::Vec3& a = npc->pos;
            math::Vec3& b = wld::fld::nannpc::g_Work.table[j].pos;
            if (std::fabs((a - b).get_x()) >= 2.5f || std::fabs(a.get_z() - b.get_z()) > 0.1f) {
                continue;
            }
            if (a.get_z() > b.get_z()) {
                b.set_z(b.get_z() + -0.15f);
            } else {
                a.set_z(a.get_z() + -0.15f);
            }
        }
    }
    as::Context::current()->done();
}

// The motions of the sailors waiting (0x7100edbac0): two NPCs each.
static const s16 s_SuifuWaitAnime[] = {
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9,
    10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19,
    -1,
};

// Where the sailors stand (0x71025ad860).
static math::Vec3 s_SuifuBasePos(0.0f, -1.5f, -22.5f);

// The sailors' behaviour while they wait (0x7100672df0).
static void updateSuifuWaitNpc(wld::fld::nannpc::NanNpc* npc) {
    npc->mode = 0;
}

// Places the 100 sailors at random behind the base position.
static void suifu100taikikan_init() {
    wld::fld::nannpc::Setup(s_SuifuEntries, nullptr, nullptr, nullptr, 100);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        wld::fld::nannpc::Id add = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(add);
        wld::fld::nannpc::Id anime = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(anime, s_SuifuWaitAnime, -1.0f);
        npc->dir = 90.0f;
        npc->pos.set_x((f32)(math::Randi(0, 134) - 100));
        npc->pos.set_y(15.0f);
        s32 z = math::Randi(0, 49) + 190;
        npc->pos.set_z((f32)i / 100.0f + (f32)z + -0.5f);
        npc->pos = s_SuifuBasePos + npc->pos * 0.1f;
        npc->update = updateSuifuWaitNpc;
    }
    as::Context::current()->done();
}

static void suifu100taikikan_away() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->dir = 90.0f;
        npc->update = gor_00::updateSuifuAwayNpc;
        npc->mode = 0;
    }
    as::Context::current()->done();
}

// The script API of namespace `gor_00`.
static as::RegisterGlobalFunction s_gundan1000tai_circle_pos_func("gor_00", asFUNCTION(gundan1000tai_circle_pos_func), "void gundan1000tai_circle_pos_func(math::Vec3& pos)");
static as::RegisterGlobalFunction s_gundan1000tai_nannpc_init("gor_00", asFUNCTION(gundan1000tai_nannpc_init), "void gundan1000tai_nannpc_init()");
static as::RegisterGlobalFunction s_gundan1000tai_setup("gor_00", asFUNCTION(gundan1000tai_setup), "int gundan1000tai_setup()");
static as::RegisterGlobalFunction s_gundan1000tai_init("gor_00", asFUNCTION(gundan1000tai_init), "void gundan1000tai_init()");
static as::RegisterGlobalFunction s_gundan1000tai_totsugeki("gor_00", asFUNCTION(gundan1000tai_totsugeki), "void gundan1000tai_totsugeki()");
static as::RegisterGlobalFunction s_gundan1000tai_areacheck("gor_00", asFUNCTION(gundan1000tai_areacheck), "void gundan1000tai_areacheck(float& mario_x, float& party_x)");
static as::RegisterGlobalFunction s_gundan1000tai_totsuend("gor_00", asFUNCTION(gundan1000tai_totsuend), "void gundan1000tai_totsuend()");
static as::RegisterGlobalFunction s_gundan1000tai_hosei("gor_00", asFUNCTION(gundan1000tai_hosei), "void gundan1000tai_hosei()");
static as::RegisterGlobalFunction s_suifu100taikikan_init("gor_00", asFUNCTION(suifu100taikikan_init), "void suifu100taikikan_init()");
static as::RegisterGlobalFunction s_suifu100taikikan_away("gor_00", asFUNCTION(suifu100taikikan_away), "void suifu100taikikan_away()");
