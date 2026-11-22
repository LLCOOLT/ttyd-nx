// The script namespace `gor_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_00_native {
HIDDEN void gundan1000tai_circle_pos_func();
HIDDEN void gundan1000tai_setup();
HIDDEN void gundan1000tai_init();
HIDDEN void gundan1000tai_areacheck();
HIDDEN void suifu100taikikan_init();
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
