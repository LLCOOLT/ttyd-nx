// The script namespace `muj_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace muj_00_native {
HIDDEN void nannpc_mode_setup();
HIDDEN void muj_00_suifu_random_sub();
HIDDEN void suifu_kyorokyoro_end();
HIDDEN void suifu_set_anime();
HIDDEN void nannpc_main_func();
// The update of a sailor (0x7100a45df0; not decompiled yet).
HIDDEN void suifu_update(wld::fld::nannpc::NanNpc* npc);
HIDDEN void tobikakaru_init();
HIDDEN void tobikakaru_end();
}  // namespace muj_00_native

using namespace muj_00_native;

namespace muj_00 {

// The state of the crowd of NPCs on the ship deck. Hidden: the crowd's update, not decompiled yet,
// is in this file in main.
extern __attribute__((visibility("hidden"))) s32 g_ActionMode;     // 0x710260b480
extern __attribute__((visibility("hidden"))) s32 g_Dai3Anime;      // 0x710260b908: 0 afford, 1 fighting, 2 loser
// The motion sequences that replace the minions' and the sailors' own (null: their default).
extern __attribute__((visibility("hidden"))) const u16* g_Dai3AnimeOverride;   // 0x710260b8a8
extern __attribute__((visibility("hidden"))) const u16* g_SuifuAnimeOverride;  // 0x710260b848
extern __attribute__((visibility("hidden"))) bool g_AvoidCamera;   // 0x710260b44c
extern __attribute__((visibility("hidden"))) f32 g_AvoidRadius;    // 0x710260b448
// FAKE: `used` keeps the stores while the camera code that reads them is not written (0x710260b920, 0x710260b930).
__attribute__((used)) math::Vec3 g_AvoidEye;
__attribute__((used)) math::Vec3 g_AvoidDir;
// The adjustment rates of the five crowds of Elmos' followers.
extern __attribute__((visibility("hidden"))) f32 g_AdjustRates[5];  // 0x710260b130
// The update of a sailor that starts its motion after its lag.
void suifu_lag_update(wld::fld::nannpc::NanNpc* npc);

}  // namespace muj_00

// The motion sequences of the sailors' modes 1 to 3: motion ids, ended by 0xffff.
static const s16 s_SuifuAnime1[] = {0x0, 0x0, 0x0, 0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x3, 0x3, 0x3, 0x4, 0x4, 0x4, 0x5, 0x5, 0x5, 0x6, 0x6, 0x6, 0x7, 0x7, 0x7, 0x8, 0x8, 0x8, 0x9, 0x9, 0x9, 0xa, 0xa, 0xa, 0xb, 0xb, 0xb, 0xc, 0xc, 0xc, 0xd, -1};
static const s16 s_SuifuAnime2[] = {0xb0, 0xb0, 0xb1, 0xb1, 0xb2, 0xb2, 0xb3, 0xb3, -1};
static const s16 s_SuifuAnime3[] = {0xb4, 0xb4, 0xb5, 0xb5, 0xb6, 0xb6, 0xb7, 0xb7, 0xb8, 0xb8,
                                    0xb9, 0xb9, 0xba, 0xba, 0xbb, 0xbb, 0xbc, 0xbc, 0xbd, 0xbd, -1};

// Counts the lag down; then the sailor starts the motion sequence of its mode at a random step.
void muj_00::suifu_lag_update(wld::fld::nannpc::NanNpc* npc) {
    npc->lag = npc->lag - pouch::g_PouchData->fieldTimeStep;
    if (npc->lag <= 0.0f) {
        npc->update = nullptr;
        const s16* anime;
        switch (npc->mode) {
        case 1:
            anime = s_SuifuAnime1;
            break;
        case 2:
            anime = s_SuifuAnime2;
            break;
        case 3:
            anime = s_SuifuAnime3;
            break;
        default:
            return;
        }
        {
            s32 count = -1;
            const s16* step = anime;
            do {
                count++;
            } while (*step++ != -1);
            if (count != 0) {
                npc->animeNum = 1;
                anime += static_cast<s32>(count * math::Randf(1.0f));
            } else {
                anime = nullptr;
                npc->animeNum = 0;
            }
            npc->animeTable = anime;
        }
    }
}

// Sets the sailors (the crowd's NPCs 10 to 104) to the motion `anime`, each after a random lag of
// up to `lag` * 0.06 seconds.
static void suifu_set_anime_lag(s32 lag, s32 anime) {
    for (s32 i = 10; i < 105; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->mode = anime;
        f32 wait = math::Randf(0.0f, lag * 0.06f);
        npc->update = muj_00::suifu_lag_update;
        npc->lag = wait;
    }
    as::Context::current()->done();
}

static void nannpc_set_action_mode(s32 action_mode) { muj_00::g_ActionMode = action_mode; }

static s32 nannpc_get_action_mode() { return muj_00::g_ActionMode; }

static void nannpc_set_dai3_anime_afford() { muj_00::g_Dai3Anime = 0; }

static void nannpc_set_dai3_anime_fighting() { muj_00::g_Dai3Anime = 1; }

static void nannpc_set_dai3_anime_loser() { muj_00::g_Dai3Anime = 2; }

// Motion sequences (pairs of motion ids, ended by 0xffff) for the minions' fall and the sailors'
// gladness.
static const u16 s_Dai3FallAnime[] = {0x91, 0x91, 0x92, 0x92, 0x93, 0x93, 0x94, 0x94, 0x95, 0x95, 0xffff};
static const u16 s_SuifuGladAnime[] = {0xab, 0xab, 0xac, 0xac, 0xad, 0xad, 0xae, 0xae, 0xaf, 0xaf, 0xffff};

static void nannpc_change_anime_dai3_fall(s32 phase) {
    if (phase == 1) {
        muj_00::g_Dai3AnimeOverride = s_Dai3FallAnime;
    }
    as::Context::current()->done();
}

static void nannpc_change_anime_suifu_glad(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride = s_SuifuGladAnime;
    }
    as::Context::current()->done();
}

// Sends the sailors (the crowd's NPCs 10 to 104) running about in the motion `anime`.
static void suifu_kyorokyoro_start(s32 anime) {
    for (s32 i = 10; i < 105; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->mode = anime;
        npc->update = suifu_update;
    }
    as::Context::current()->done();
}

static void nannpc_change_anime_dai3_default(s32 phase) {
    if (phase == 1) {
        muj_00::g_Dai3AnimeOverride = nullptr;
    }
    as::Context::current()->done();
}

static void nannpc_change_anime_suifu_default(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride = nullptr;
    }
    as::Context::current()->done();
}

static void muj_00_suifu_random_loop() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::nannpc::NanNpc* npc = wld::fld::nannpc::g_Work.table;
    f32 x = mario->m_Position.get_x();
    npc->pos.set_x(x);
    npc->prevPos.set_x(x);
    f32 y = mario->m_Position.get_y();
    npc->pos.set_y(y);
    npc->prevPos.set_y(y);
    npc->pos.set_z(mario->m_Position.get_z());
    // FAKE: z copied as a lane of the new position (`mov v.s[2], v.s[2]`); prevPos.set_z(pos.get_z())
    // reuses the loaded scalar for both
    npc->prevPos._v = vcopyq_laneq_f32(npc->prevPos._v, 2, npc->pos._v, 2);
    npc->prevPos._v = vsetq_lane_f32(0.0f, npc->prevPos._v, 3);
    as::Context::running()->wait();
}

static void nannpc_adjus_elmost_init(f32 adjustRate) {
    for (s32 i = 0; i < 5; i++) {
        muj_00::g_AdjustRates[i] = adjustRate;
    }
}

static void tobikakaru_avoid_camera_on(const math::Vec3& eye, const math::Vec3& at, const f32 radius) {
    if (!(eye == at)) {
        math::Vec3 dir = at - eye;
        math::Vec3 from = eye;
        muj_00::g_AvoidEye = from;
        dir.Normalize();
        muj_00::g_AvoidDir = dir;
        muj_00::g_AvoidCamera = true;
        muj_00::g_AvoidRadius = radius;
    }
}

static void tobikakaru_avoid_camera_off() { muj_00::g_AvoidCamera = false; }

const s32 NanNpcActionMode_Default = 0;  // 0x7100d4fd94
const s32 NanNpcActionMode_LookShip = 1;  // 0x7100d4fd98
const s32 NanNpcActionMode_Attack = 2;  // 0x7100d4fd9c
const s32 NanNpcActionMode_Event = 3;  // 0x7100d4fda0
const s32 NanNpcActionMode_num = 4;  // 0x7100d4fda4
const s32 NanNpcPhase_None = 0;  // 0x7100d4fda8
const s32 NanNpcPhase_Ground = 1;  // 0x7100d4fdac
const s32 NanNpcPhase_Floating = 2;  // 0x7100d4fdb0
const s32 NanNpcPhase_Sail = 3;  // 0x7100d4fdb4
const s32 NanNpcPhase_num = 4;  // 0x7100d4fdb8

// The script API of namespace `muj_00`.
static as::RegisterGlobalProperty s_NanNpcActionMode_Default("muj_00", "const as_s32 NanNpcActionMode_Default", &NanNpcActionMode_Default);
static as::RegisterGlobalProperty s_NanNpcActionMode_LookShip("muj_00", "const as_s32 NanNpcActionMode_LookShip", &NanNpcActionMode_LookShip);
static as::RegisterGlobalProperty s_NanNpcActionMode_Attack("muj_00", "const as_s32 NanNpcActionMode_Attack", &NanNpcActionMode_Attack);
static as::RegisterGlobalProperty s_NanNpcActionMode_Event("muj_00", "const as_s32 NanNpcActionMode_Event", &NanNpcActionMode_Event);
static as::RegisterGlobalProperty s_NanNpcActionMode_num("muj_00", "const as_s32 NanNpcActionMode_num", &NanNpcActionMode_num);
static as::RegisterGlobalProperty s_NanNpcPhase_None("muj_00", "const as_s32 NanNpcPhase_None", &NanNpcPhase_None);
static as::RegisterGlobalProperty s_NanNpcPhase_Ground("muj_00", "const as_s32 NanNpcPhase_Ground", &NanNpcPhase_Ground);
static as::RegisterGlobalProperty s_NanNpcPhase_Floating("muj_00", "const as_s32 NanNpcPhase_Floating", &NanNpcPhase_Floating);
static as::RegisterGlobalProperty s_NanNpcPhase_Sail("muj_00", "const as_s32 NanNpcPhase_Sail", &NanNpcPhase_Sail);
static as::RegisterGlobalProperty s_NanNpcPhase_num("muj_00", "const as_s32 NanNpcPhase_num", &NanNpcPhase_num);
static as::RegisterGlobalFunction s_nannpc_mode_setup("muj_00", asFUNCTION(nannpc_mode_setup), "void nannpc_mode_setup()");
static as::RegisterGlobalFunction s_muj_00_suifu_random_sub("muj_00", asFUNCTION(muj_00_suifu_random_sub), "void muj_00_suifu_random_sub()");
static as::RegisterGlobalFunction s_muj_00_suifu_random_loop("muj_00", asFUNCTION(muj_00_suifu_random_loop), "void muj_00_suifu_random_loop()");
static as::RegisterGlobalFunction s_suifu_kyorokyoro_start("muj_00", asFUNCTION(suifu_kyorokyoro_start), "void suifu_kyorokyoro_start(int nAnime)");
static as::RegisterGlobalFunction s_suifu_kyorokyoro_end("muj_00", asFUNCTION(suifu_kyorokyoro_end), "void suifu_kyorokyoro_end(int nCode)");
static as::RegisterGlobalFunction s_suifu_set_anime("muj_00", asFUNCTION(suifu_set_anime), "void suifu_set_anime(int nAnime)");
static as::RegisterGlobalFunction s_suifu_set_anime_lag("muj_00", asFUNCTION(suifu_set_anime_lag), "void suifu_set_anime_lag(int nLag, int nAnime)");
static as::RegisterGlobalFunction s_nannpc_set_action_mode("muj_00", asFUNCTION(nannpc_set_action_mode), "void nannpc_set_action_mode(s32 action_mode)");
static as::RegisterGlobalFunction s_nannpc_get_action_mode("muj_00", asFUNCTION(nannpc_get_action_mode), "s32 nannpc_get_action_mode()");
static as::RegisterGlobalFunction s_nannpc_set_dai3_anime_afford("muj_00", asFUNCTION(nannpc_set_dai3_anime_afford), "void nannpc_set_dai3_anime_afford()");
static as::RegisterGlobalFunction s_nannpc_set_dai3_anime_fighting("muj_00", asFUNCTION(nannpc_set_dai3_anime_fighting), "void nannpc_set_dai3_anime_fighting()");
static as::RegisterGlobalFunction s_nannpc_set_dai3_anime_loser("muj_00", asFUNCTION(nannpc_set_dai3_anime_loser), "void nannpc_set_dai3_anime_loser()");
static as::RegisterGlobalFunction s_nannpc_change_anime_dai3_fall("muj_00", asFUNCTION(nannpc_change_anime_dai3_fall), "void nannpc_change_anime_dai3_fall(s32 phase)");
static as::RegisterGlobalFunction s_nannpc_change_anime_dai3_default("muj_00", asFUNCTION(nannpc_change_anime_dai3_default), "void nannpc_change_anime_dai3_default(s32 phase)");
static as::RegisterGlobalFunction s_nannpc_change_anime_suifu_glad("muj_00", asFUNCTION(nannpc_change_anime_suifu_glad), "void nannpc_change_anime_suifu_glad(s32 phase)");
static as::RegisterGlobalFunction s_nannpc_change_anime_suifu_default("muj_00", asFUNCTION(nannpc_change_anime_suifu_default), "void nannpc_change_anime_suifu_default(s32 phase)");
static as::RegisterGlobalFunction s_nannpc_main_func("muj_00", asFUNCTION(nannpc_main_func), "void nannpc_main_func(array<f32>& nannpc_array, s32 nannpc_array_len)");
static as::RegisterGlobalFunction s_nannpc_adjus_elmost_init("muj_00", asFUNCTION(nannpc_adjus_elmost_init), "void nannpc_adjus_elmost_init(f32 adjustRate)");
static as::RegisterGlobalFunction s_tobikakaru_init("muj_00", asFUNCTION(tobikakaru_init), "void tobikakaru_init(array<f32>& nannpc_array2, s32 nannpc_array_len)");
static as::RegisterGlobalFunction s_tobikakaru_end("muj_00", asFUNCTION(tobikakaru_end), "void tobikakaru_end()");
static as::RegisterGlobalFunction s_tobikakaru_avoid_camera_on("muj_00", asFUNCTION(tobikakaru_avoid_camera_on), "void tobikakaru_avoid_camera_on(const math::Vec3& eye, const math::Vec3& at, const f32 radius)");
static as::RegisterGlobalFunction s_tobikakaru_avoid_camera_off("muj_00", asFUNCTION(tobikakaru_avoid_camera_off), "void tobikakaru_avoid_camera_off()");
