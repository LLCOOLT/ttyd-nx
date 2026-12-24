// The script namespace `muj_00`.

#include <cstdio>
#include <cstring>
#include <vector>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/mobj/mobj.h"
#define WLD_FLD_NANNPC_ANIME_ID_NOESCAPE
#include "wld/fld/nannpc.h"
#include "math/bezier.h"
#include "math/math.h"
#include "math/matrix.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/cam/manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "wld/base/model.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <string>

// The NPCs of the crowd, by their numbers: Mario's double (0) and nine more, then these three groups.
const s32 SUIFU_FIRST = 10;  // the sailors
const s32 SUIFU_NUM = 95;
const s32 SUIFU_END = SUIFU_FIRST + SUIFU_NUM;
const s32 CROWD2_FIRST = SUIFU_END;  // the second crowd
const s32 CROWD2_NUM = 100;
const s32 CROWD2_END = CROWD2_FIRST + CROWD2_NUM;
const s32 DAI3_FIRST = CROWD2_END;  // the X-Naut minions
const s32 DAI3_NUM = 100;
const s32 DAI3_END = DAI3_FIRST + DAI3_NUM;
const s32 CROWD_NPC_NUM = DAI3_END;

// What the crowds do (nannpc_set_action_mode).
const s32 NanNpcActionMode_Default = 0;
const s32 NanNpcActionMode_LookShip = 1;
const s32 NanNpcActionMode_Attack = 2;
const s32 NanNpcActionMode_Event = 3;
const s32 NanNpcActionMode_num = 4;
// How far an NPC has come on its way from ship to ship (muj_00::GetCrowdPos).
const s32 NanNpcPhase_None = 0;
const s32 NanNpcPhase_Ground = 1;
const s32 NanNpcPhase_Floating = 2;
const s32 NanNpcPhase_Sail = 3;
const s32 NanNpcPhase_num = 4;

/** The update of a sailor. */
static void suifu_update(wld::fld::nannpc::NanNpc* npc);

namespace muj_00 {

// The state of the crowd of NPCs on the ship deck.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) s32 g_ActionMode;  // NanNpcActionMode_*
extern __attribute__((visibility("hidden"))) s32 g_Dai3Anime;      // 0 afford, 1 fighting, 2 loser
// The motion sequences that replace the minions' and the sailors' own (null: their default), as
// set over the last frames: nannpc_main_func shifts each list by one every frame, [0] the newest.
const s32 OVERRIDE_HISTORY = 12;
extern __attribute__((visibility("hidden"))) const u16* g_Dai3AnimeOverride[OVERRIDE_HISTORY];
extern __attribute__((visibility("hidden"))) const u16* g_SuifuAnimeOverride[OVERRIDE_HISTORY];
extern __attribute__((visibility("hidden"))) bool g_AvoidCamera;
extern __attribute__((visibility("hidden"))) f32 g_AvoidRadius;
// The point the sailors' places are measured from, built by the static initialiser.
// FAKE: `used` keeps the reads in muj_00_suifu_random_sub: link-time optimisation would fold its value into them.
__attribute__((visibility("hidden"), used)) math::Vec3 g_SuifuOrigin(-141.0f, -3.5f, 0.0f);
// The camera's eye and line of sight that the flying NPCs keep clear of.
math::Vec3 g_AvoidEye;
math::Vec3 g_AvoidDir;
/** The adjustment rates of the five groups of Embers. */
extern __attribute__((visibility("hidden"))) f32 g_AdjustRates[5];
/** The update of a sailor that starts its motion after its lag. */
void suifu_lag_update(wld::fld::nannpc::NanNpc* npc);

}  // namespace muj_00

/** The motion sequences of the sailors' modes 1 to 3: motion ids, ended by 0xffff. */
static s16 s_SuifuAnime1[] = {0x0, 0x0, 0x0, 0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x3, 0x3, 0x3, 0x4, 0x4, 0x4, 0x5, 0x5, 0x5, 0x6, 0x6, 0x6, 0x7, 0x7, 0x7, 0x8, 0x8, 0x8, 0x9, 0x9, 0x9, 0xa, 0xa, 0xa, 0xb, 0xb, 0xb, 0xc, 0xc, 0xc, 0xd, -1};
static s16 s_SuifuAnime2[] = {0xb0, 0xb0, 0xb1, 0xb1, 0xb2, 0xb2, 0xb3, 0xb3, -1};
static s16 s_SuifuAnime3[] = {0xb4, 0xb4, 0xb5, 0xb5, 0xb6, 0xb6, 0xb7, 0xb7, 0xb8, 0xb8,
                              0xb9, 0xb9, 0xba, 0xba, 0xbb, 0xbb, 0xbc, 0xbc, 0xbd, 0xbd, -1};

/** Counts the lag down; then the sailor starts the motion sequence of its mode at a random step. */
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

static void SetRandomStep(wld::fld::nannpc::NanNpc* npc, const s16* table);

/**
 * Starts the sailors at once in the motion sequence `anime` (1 to 3), each at a
 * random step; any other value only stops their own behaviour.
 */
static void suifu_set_anime(s32 anime) {
    switch (anime) {
    case 1:
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
        }
        break;
    case 2:
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime2);
        }
        break;
    case 3:
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime3);
        }
        break;
    default:
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
        }
        break;
    }
    as::Context::current()->done();
}

/**
 * Sets the sailors to the motion `anime`, each after a random lag of up to
 * `lag` * 0.06 seconds.
 */
static void suifu_set_anime_lag(s32 lag, s32 anime) {
    for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->mode = anime;
        f32 wait = math::Randf(0.0f, lag * 0.06f);
        npc->update = muj_00::suifu_lag_update;
        npc->lag = wait;
    }
    as::Context::current()->done();
}

/** Sets what the crowd on the ships does. */
static void nannpc_set_action_mode(s32 action_mode) { muj_00::g_ActionMode = action_mode; }

/** What the crowd on the ships does. */
static s32 nannpc_get_action_mode() { return muj_00::g_ActionMode; }

/** Gives the minions the animation in which they take it easy. */
static void nannpc_set_dai3_anime_afford() { muj_00::g_Dai3Anime = 0; }

/** Gives the minions the animation in which they fight. */
static void nannpc_set_dai3_anime_fighting() { muj_00::g_Dai3Anime = 1; }

/** Gives the minions the animation in which they have lost. */
static void nannpc_set_dai3_anime_loser() { muj_00::g_Dai3Anime = 2; }

/**
 * Motion sequences (pairs of motion ids, ended by 0xffff) for the minions' fall and the sailors' gladness.
 */
static const u16 s_Dai3FallAnime[] = {0x91, 0x91, 0x92, 0x92, 0x93, 0x93, 0x94, 0x94, 0x95, 0x95, 0xffff};
static const u16 s_SuifuGladAnime[] = {0xab, 0xab, 0xac, 0xac, 0xad, 0xad, 0xae, 0xae, 0xaf, 0xaf, 0xffff};

/** Lets the minions fall over, when `phase` is 1. */
static void nannpc_change_anime_dai3_fall(s32 phase) {
    if (phase == 1) {
        muj_00::g_Dai3AnimeOverride[0] = s_Dai3FallAnime;
    }
    as::Context::current()->done();
}

/** Lets the sailors be glad, when `phase` is 1. */
static void nannpc_change_anime_suifu_glad(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride[0] = s_SuifuGladAnime;
    }
    as::Context::current()->done();
}

/** Sends the sailors running about in the motion `anime`. */
static void suifu_kyorokyoro_start(s32 anime) {
    for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->mode = anime;
        npc->update = suifu_update;
    }
    as::Context::current()->done();
}

/** Gives the minions their usual animations again, when `phase` is 1. */
static void nannpc_change_anime_dai3_default(s32 phase) {
    if (phase == 1) {
        muj_00::g_Dai3AnimeOverride[0] = nullptr;
    }
    as::Context::current()->done();
}

/** Gives the sailors their usual animations again, when `phase` is 1. */
static void nannpc_change_anime_suifu_default(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride[0] = nullptr;
    }
    as::Context::current()->done();
}

namespace {

/**
 * The places of the sailors, in tenths from muj_00::g_SuifuOrigin, and their
 * directions.
 */
struct SuifuPlace {
    f32 x, y, z;
    f32 dir;
};

}  // namespace

static const SuifuPlace s_SuifuPlaces[SUIFU_NUM] = {
    {1289.0f, 35.0f, -419.0f, 270.0f},
    {1214.0f, 35.0f, -335.0f, 90.0f},
    {1264.0f, 35.0f, -358.0f, 270.0f},
    {1306.0f, 35.0f, -462.0f, 90.0f},
    {1273.0f, 35.0f, -431.0f, 270.0f},
    {1153.0f, 35.0f, -500.0f, 90.0f},
    {1327.0f, 35.0f, -369.0f, 270.0f},
    {1201.0f, 35.0f, -468.0f, 90.0f},
    {1364.0f, 35.0f, -494.0f, 270.0f},
    {1190.0f, 35.0f, -443.0f, 90.0f},
    {1275.0f, 35.0f, -455.0f, 270.0f},
    {1215.0f, 35.0f, -425.0f, 90.0f},
    {1185.0f, 35.0f, -388.0f, 270.0f},
    {1167.0f, 35.0f, -399.0f, 90.0f},
    {1162.0f, 35.0f, -468.0f, 270.0f},
    {1208.0f, 35.0f, -441.0f, 90.0f},
    {1219.0f, 35.0f, -350.0f, 270.0f},
    {1261.0f, 35.0f, -415.0f, 90.0f},
    {1306.0f, 35.0f, -416.0f, 270.0f},
    {1160.0f, 35.0f, -341.0f, 90.0f},
    {1209.0f, 35.0f, -486.0f, 270.0f},
    {1348.0f, 35.0f, -468.0f, 90.0f},
    {1215.0f, 35.0f, -397.0f, 270.0f},
    {1202.0f, 35.0f, -404.0f, 90.0f},
    {1143.0f, 35.0f, -347.0f, 270.0f},
    {1246.0f, 35.0f, -435.0f, 90.0f},
    {1163.0f, 35.0f, -321.0f, 270.0f},
    {1251.0f, 33.0f, -458.0f, 99.0f},
    {1203.0f, 35.0f, -346.0f, 270.0f},
    {1371.0f, 35.0f, -356.0f, 90.0f},
    {1231.0f, 35.0f, -400.0f, 270.0f},
    {1366.0f, 35.0f, -472.0f, 90.0f},
    {1285.0f, 35.0f, -357.0f, 270.0f},
    {1145.0f, 35.0f, -375.0f, 90.0f},
    {1234.0f, 35.0f, -483.0f, 270.0f},
    {1133.0f, 35.0f, -469.0f, 90.0f},
    {1325.0f, 35.0f, -419.0f, 270.0f},
    {1230.0f, 35.0f, -368.0f, 90.0f},
    {1279.0f, 35.0f, -337.0f, 270.0f},
    {1133.0f, 35.0f, -454.0f, 90.0f},
    {1232.0f, 35.0f, -424.0f, 270.0f},
    {1136.0f, 35.0f, -436.0f, 90.0f},
    {1132.0f, 35.0f, -403.0f, 270.0f},
    {1203.0f, 35.0f, -386.0f, 90.0f},
    {1333.0f, 35.0f, -392.0f, 270.0f},
    {1238.0f, 35.0f, -323.0f, 90.0f},
    {1234.0f, 35.0f, -452.0f, 270.0f},
    {1278.0f, 35.0f, -470.0f, 90.0f},
    {1131.0f, 35.0f, -360.0f, 270.0f},
    {1300.0f, 35.0f, -434.0f, 90.0f},
    {1317.0f, 35.0f, -399.0f, 270.0f},
    {1219.0f, 35.0f, -382.0f, 90.0f},
    {1289.0f, 35.0f, -482.0f, 270.0f},
    {1341.0f, 35.0f, -410.0f, 90.0f},
    {1354.0f, 35.0f, -426.0f, 270.0f},
    {1150.0f, 35.0f, -397.0f, 90.0f},
    {1313.0f, 35.0f, -321.0f, 270.0f},
    {1130.0f, 35.0f, -388.0f, 90.0f},
    {1268.0f, 35.0f, -401.0f, 270.0f},
    {1183.0f, 35.0f, -320.0f, 90.0f},
    {1208.0f, 35.0f, -366.0f, 270.0f},
    {1237.0f, 35.0f, -386.0f, 90.0f},
    {1319.0f, 35.0f, -433.0f, 270.0f},
    {1314.0f, 35.0f, -479.0f, 90.0f},
    {1147.0f, 35.0f, -329.0f, 270.0f},
    {1361.0f, 35.0f, -455.0f, 90.0f},
    {1144.0f, 35.0f, -487.0f, 270.0f},
    {1164.0f, 35.0f, -484.0f, 90.0f},
    {1330.0f, 35.0f, -496.0f, 270.0f},
    {1352.0f, 35.0f, -383.0f, 90.0f},
    {1290.0f, 35.0f, -449.0f, 270.0f},
    {1119.0f, 35.0f, -372.0f, 90.0f},
    {1245.0f, 35.0f, -414.0f, 270.0f},
    {1306.0f, 35.0f, -351.0f, 90.0f},
    {1169.0f, 35.0f, -366.0f, 270.0f},
    {1313.0f, 35.0f, -378.0f, 90.0f},
    {1256.0f, 35.0f, -385.0f, 270.0f},
    {1362.0f, 35.0f, -370.0f, 90.0f},
    {1333.0f, 35.0f, -480.0f, 270.0f},
    {1183.0f, 35.0f, -346.0f, 90.0f},
    {1120.0f, 35.0f, -484.0f, 270.0f},
    {1193.0f, 35.0f, -427.0f, 90.0f},
    {1269.0f, 35.0f, -496.0f, 270.0f},
    {1129.0f, 35.0f, -348.0f, 90.0f},
    {1370.0f, 35.0f, -437.0f, 270.0f},
    {1249.0f, 35.0f, -340.0f, 90.0f},
    {1326.0f, 35.0f, -350.0f, 270.0f},
    {1298.0f, 35.0f, -330.0f, 90.0f},
    {1246.0f, 35.0f, -369.0f, 270.0f},
    {1178.0f, 35.0f, -473.0f, 90.0f},
    {1327.0f, 35.0f, -461.0f, 270.0f},
    {1335.0f, 35.0f, -447.0f, 90.0f},
    {1343.0f, 35.0f, -367.0f, 270.0f},
    {1293.0f, 35.0f, -370.0f, 90.0f},
    {1356.0f, 35.0f, -338.0f, 270.0f},
};

/** The crowd NPC named by `index` ("%06x"), searched in the table without an end check. */
static wld::fld::nannpc::NanNpc* FindSuifu(s64 index) {
    wld::fld::nannpc::NanNpc* table;
    s64 i = 0;
    do {
        table = wld::fld::nannpc::g_Work.table;
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", static_cast<s32>(index));
    } while (std::strcmp(table[i++].name, wld::fld::nannpc::g_NameBuffer) != 0);
    return &table[i - 1];
}

/** Places the sailors on the deck, pushing each other apart, and sizes them and Mario's double (NPC 0). */
static void muj_00_suifu_random_sub() {
    wld::fld::nannpc::Id flag;
    wld::fld::nannpc::Id separate;
    wld::fld::nannpc::Id size;
    wld::fld::nannpc::Id first;
    wld::fld::nannpc::Id size2;
    wld::fld::nannpc::g_Work.subFunc = wld::fld::nannpc::Separate;
    const f32* places = &s_SuifuPlaces[0].x;
    s64 idx = 0;
    for (s64 i = SUIFU_FIRST; i < SUIFU_END; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        f32 x = places[idx] * 0.1f + muj_00::g_SuifuOrigin.get_x();
        npc->pos.set_x(x);
        npc->prevPos.set_x(x);
        f32 y = places[idx + 1] * 0.1f + muj_00::g_SuifuOrigin.get_y();
        npc->pos.set_y(y);
        npc->prevPos.set_y(y);
        f32 z = places[idx + 2] * 0.1f + muj_00::g_SuifuOrigin.get_z();
        npc->pos.set_z(z);
        npc->prevPos.set_z(z);
        npc->dir = places[idx + 3];
        idx += 4;
        flag.kind = wld::fld::nannpc::ID_INDEX;
        flag.index = i;
        wld::fld::nannpc::SetNFlag(flag, 1, 2);
        FindSuifu(i)->paper->flags |= 1;
        separate.kind = wld::fld::nannpc::ID_INDEX;
        separate.index = i;
        wld::fld::nannpc::SetNFlag(separate, 0, 4);
        wld::fld::nannpc::NanNpc* suifu = FindSuifu(i);
        suifu->paper->flags |= 0x10;
        suifu->paper->shadowY = 3.5f;
        size.kind = wld::fld::nannpc::ID_INDEX;
        size.index = i;
        wld::fld::nannpc::SetSize(size, 3.0f, 1.5f);
    }
    first.kind = wld::fld::nannpc::ID_INDEX;
    first.index = 0;
    wld::fld::nannpc::SetNFlag(first, 0, 4);
    size2.kind = wld::fld::nannpc::ID_INDEX;
    size2.index = 0;
    wld::fld::nannpc::SetSize(size2, 3.0f, 2.0f);
    as::Context::current()->done();
}

/** Keeps the first member of the crowd at Mario's place. It never ends by itself. */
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
    // FAKE: z copied as a component of the whole vector; prevPos.set_z(pos.get_z()) would read it once for
    // both.
    npc->prevPos._v = vcopyq_laneq_f32(npc->prevPos._v, 2, npc->pos._v, 2);
    npc->prevPos._v = vsetq_lane_f32(0.0f, npc->prevPos._v, 3);
    as::Context::running()->wait();
}

/** Sets how strongly each of the five groups of Embers is moved to its place. Guess: from the name. */
static void nannpc_adjus_elmost_init(f32 adjustRate) {
    for (s32 i = 0; i < 5; i++) {
        muj_00::g_AdjustRates[i] = adjustRate;
    }
}

/** Lets those that leap to the other ship keep clear of the camera's view, within `radius`. */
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

/** Ends tobikakaru_avoid_camera_on. */
static void tobikakaru_avoid_camera_off() { muj_00::g_AvoidCamera = false; }

namespace muj_00 {

/** One cell of a ship (0x40 bytes): the matrix of one of its locators (CollectShipCells). */
struct ShipCell {
    ShipCell() {}
    math::Mtx43 mtx;
};

/** The layout of a ship's cells (0xc bytes): rows of `layers` x `columns` cells (by ship kind). */
struct ShipGrid {
    ShipGrid(s32 c, s32 l, s32 r) : columns(c), layers(l), rows(r) {}
    s32 columns;
    s32 layers;
    s32 rows;
};
extern __attribute__((visibility("hidden"))) ShipGrid g_ShipGrids[4];

/**
 * Collects the cells of ship `ship` (2: Cortez's, 3: Lord Crump's), and places the crowd's NPCs `first`
 * to `first + count - 1` from `array` (`len` floats per NPC) clear of the ships, with the motion tables and
 * the override history.
 */
void CollectShipCells(wld::fld::mobj::MobjHandle ship, s32 kind, std::vector<ShipCell>* cells);
static void PlaceCrowd(CScriptArray& array, s32 len, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                s32 first, s32 count, const s16* anime, const s16* anime2, const u16** override);
/** A crowd NPC's place from its array values (PlaceCrowd), and a flying NPC's place along its arc. */
s32 GetCrowdPos(f32 u, f32 v, f32 h, s32 cell, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                math::Vec3* pos, f32* dir, f32* rate);
math::Vec3 GetJumpPos(f32 t, wld::fld::nannpc::NanNpc* npc, const s16* anime);

/**
 * The work of one NPC flying at the ship (tobikakaru_init; 0x60 bytes): it waits at its place (TOBI_WAIT),
 * crosses to its seat on the other ship (TOBI_GO), waits there (TOBI_SEAT_WAIT) and comes back (TOBI_BACK),
 * by PlaceCrowd.
 */
enum TobiState {
    TOBI_START = 0,
    TOBI_WAIT = 1,
    TOBI_GO = 2,
    TOBI_SEAT_WAIT = 3,
    TOBI_BACK = 4,
};
struct TobiWork {
    s32 m_Group;        // 0x0: 0 the sailors, 1 the second crowd, 2 the minions
    s32 m_State;        // 0x4: TobiState
    f32 m_Duration;     // 0x8: the frames the wait or the crossing takes
    f32 m_Timer;        // 0xc: the frames of it so far
    math::Vec3 m_From;  // 0x10: where the crossing starts (GetJumpPos)
    math::Vec3 m_To;    // 0x20: and ends
    f32 m_Height;       // 0x30: the height of its top
    f32 m_Peak;         // 0x34: when (0 to 1) it reaches the top
    f32 m_SwayPeriod;   // 0x38: the frames of one sway of a walk across
    f32 m_SwayPhase;    // 0x3c: where (0 to 1) in it the NPC starts
    u32 m_StartFrame;   // 0x40: sys::g_Counter when it started
    bool m_Hurt;        // 0x44: set once it has been at it 72 frames: it may show its damage motion
    s32 m_Cell;         // 0x48: its seat (GetCrowdPos)
    f32 m_Param[3];     // 0x4c: the array's next three values: the seat's place in the cell
    u8 pad_58[0x60 - 0x58];
};
static_assert(sizeof(TobiWork) == 0x60, "TobiWork layout");

// The flying NPCs' works (CROWD_NPC_NUM of them from the script allocator).
extern __attribute__((visibility("hidden"))) TobiWork* g_TobiWork;

}  // namespace muj_00

/** The motions of the second crowd and of the minions by g_Dai3Anime. */
static const s16 s_Crowd2Anime[] = {24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, -1};
static s16 s_Dai3AnimeAfford[] = {34, 34, 34, 35, 35, 35, 36, 36, 36, 37, 37, 37, 38, 38,
                                        38, 39, 39, 39, 40, 40, 40, 41, 41, 41, 42, 42, 42, 43,
                                        43, 43, 44, 44, 44, 45, 45, 45, 46, 46, 46, 47, -1};
static const s16 s_Dai3AnimeFighting[] = {135, 135, 136, 136, 137, 137, 138, 138, 139, 139, 140,
                                          140, 141, 141, 142, 142, 143, 143, 144, 144, -1};
static const s16 s_Dai3AnimeLoser[] = {150, 150, 151, 151, 152, 152, 153, 153, 154, 154, 155,
                                       155, 156, 156, 157, 157, 158, 158, 159, 159, 160, 160,
                                       161, 161, 162, 162, 163, 163, 164, 164, -1};
static const s16 s_Dai3Anime2Afford[] = {62, 62, 62, 63, 63, 63, 64, 64, 64, 65, 65, 65, 66, 66,
                                         66, 67, 67, 67, 68, 68, 68, 69, 69, 69, 70, 70, 70, 71,
                                         71, 71, 72, 72, 72, 73, 73, 73, 74, 74, 74, 75, -1};
static const s16 s_Dai3Anime2Loser[] = {165, 165, 166, 166, 167, 167, 168, 168, 169, 169, 170, 170, -1};
static const s16* const s_Dai3Animes[3] = {s_Dai3AnimeAfford, s_Dai3AnimeFighting, s_Dai3AnimeLoser};
// FAKE: `used` and elements that are not const keep the table one of pointers; the link would turn it into
// one of 32-bit offsets.
static __attribute__((used)) const s16* s_Dai3Animes2[3] = {s_Dai3Anime2Afford, s_Dai3Anime2Afford, s_Dai3Anime2Loser};

/** Gives `npc` a random step of `table` (ids ended by -1), or none for an empty table. */
static void SetRandomStep(wld::fld::nannpc::NanNpc* npc, const s16* table) {
    s32 count = -1;
    const s16* step = table;
    do {
        count++;
    } while (*step++ != -1);
    if (count == 0) {
        table = nullptr;
        npc->animeNum = 0;
    } else {
        npc->animeNum = 1;
        f32 fcount = static_cast<f32>(count);
        table += static_cast<s32>(math::Randf(1.0f) * fcount);
    }
    const s16*& stepTable = npc->animeTable;
    stepTable = table;
}

/** The crowd's models: the sailors', the Embers' and the minions' motions. */
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"ボロ水夫", "N_WaitA1", 0.0f},
    {"ボロ水夫", "N_WaitA1", 11.0f},
    {"ボロ水夫", "N_WaitA1", 23.0f},
    {"ボロ水夫", "N_WaitA1", 34.0f},
    {"ボロ水夫", "N_WaitA1", 46.0f},
    {"ボロ水夫", "N_WaitA1", 57.0f},
    {"ボロ水夫", "N_WaitA1", 69.0f},
    {"ボロ水夫", "N_WaitA1", 80.0f},
    {"ボロ水夫", "N_WaitA1", 91.0f},
    {"ボロ水夫", "N_WaitA1", 103.0f},
    {"ボロ水夫", "N_WaitA1", 114.0f},
    {"ボロ水夫", "N_WaitA1", 126.0f},
    {"ボロ水夫", "N_WaitA1", 137.0f},
    {"ボロ水夫", "N_WaitA1", 149.0f},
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
    {"エルモス", "N_WaitA1", 0.0f},
    {"エルモス", "N_WaitA1", 2.0f},
    {"エルモス", "N_WaitA1", 4.0f},
    {"エルモス", "N_WaitA1", 6.0f},
    {"エルモス", "N_WaitA1", 8.0f},
    {"エルモス", "N_WaitA1", 10.0f},
    {"エルモス", "N_WaitA1", 12.0f},
    {"エルモス", "N_WaitA1", 14.0f},
    {"エルモス", "N_WaitA1", 16.0f},
    {"エルモス", "N_WaitA1", 18.0f},
    {"軍団ザコ敵", "N_WaitA1", 0.0f},
    {"軍団ザコ敵", "N_WaitA1", 3.0f},
    {"軍団ザコ敵", "N_WaitA1", 6.0f},
    {"軍団ザコ敵", "N_WaitA1", 9.0f},
    {"軍団ザコ敵", "N_WaitA1", 12.0f},
    {"軍団ザコ敵", "N_WaitA1", 15.0f},
    {"軍団ザコ敵", "N_WaitA1", 18.0f},
    {"軍団ザコ敵", "N_WaitA1", 21.0f},
    {"軍団ザコ敵", "N_WaitA1", 24.0f},
    {"軍団ザコ敵", "N_WaitA1", 27.0f},
    {"軍団ザコ敵", "N_WaitA1", 30.0f},
    {"軍団ザコ敵", "N_WaitA1", 33.0f},
    {"軍団ザコ敵", "N_WaitA1", 36.0f},
    {"軍団ザコ敵", "N_WaitA1", 39.0f},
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
    {"軍団ザコ敵", "N_DangleA1", 0.0f},
    {"軍団ザコ敵", "N_DangleA1", 3.0f},
    {"軍団ザコ敵", "N_DangleA1", 6.0f},
    {"軍団ザコ敵", "N_DangleA1", 9.0f},
    {"軍団ザコ敵", "N_DangleA1", 12.0f},
    {"軍団ザコ敵", "N_DangleA1", 15.0f},
    {"軍団ザコ敵", "N_DangleA1", 18.0f},
    {"軍団ザコ敵", "N_DangleA1", 21.0f},
    {"軍団ザコ敵", "N_DangleA1", 24.0f},
    {"軍団ザコ敵", "N_DangleA1", 27.0f},
    {"軍団ザコ敵", "N_DangleA1", 30.0f},
    {"軍団ザコ敵", "N_DangleA1", 33.0f},
    {"軍団ザコ敵", "N_DangleA1", 36.0f},
    {"軍団ザコ敵", "N_DangleA1", 39.0f},
    {"軍団ザコ敵", "N_AttackA1", 0.0f},
    {"軍団ザコ敵", "N_AttackA1", 2.0f},
    {"軍団ザコ敵", "N_AttackA1", 4.0f},
    {"軍団ザコ敵", "N_AttackA1", 6.0f},
    {"軍団ザコ敵", "N_AttackA1", 8.0f},
    {"軍団ザコ敵", "N_AttackA1", 10.0f},
    {"軍団ザコ敵", "N_AttackA1", 12.0f},
    {"軍団ザコ敵", "N_AttackA1", 14.0f},
    {"軍団ザコ敵", "N_AttackA1", 16.0f},
    {"軍団ザコ敵", "N_AttackA1", 18.0f},
    {"軍団ザコ敵", "N_AttackA1", 20.0f},
    {"軍団ザコ敵", "N_AttackA1", 22.0f},
    {"軍団ザコ敵", "N_AttackA1", 24.0f},
    {"軍団ザコ敵", "N_DamageA1", 0.0f},
    {"軍団ザコ敵", "N_DamageA1", 2.0f},
    {"軍団ザコ敵", "N_DamageA1", 4.0f},
    {"軍団ザコ敵", "N_DamageA1", 6.0f},
    {"軍団ザコ敵", "N_DamageA1", 8.0f},
    {"軍団ザコ敵", "N_DamageA1", 10.0f},
    {"軍団ザコ敵", "N_DamageA1", 12.0f},
    {"軍団ザコ敵", "N_JumpA1", 0.0f},
    {"軍団ザコ敵", "N_JumpB1", 0.0f},
    {"ボロ水夫", "N_RunB1", 0.0f},
    {"ボロ水夫", "N_RunB1", 2.0f},
    {"ボロ水夫", "N_RunB1", 4.0f},
    {"ボロ水夫", "N_RunB1", 6.0f},
    {"ボロ水夫", "N_RunB1", 8.0f},
    {"ボロ水夫", "N_RunB1", 10.0f},
    {"ボロ水夫", "N_RunB1", 12.0f},
    {"ボロ水夫", "N_RunB1", 14.0f},
    {"ボロ水夫", "N_RunB1", 16.0f},
    {"ボロ水夫", "N_RunB1", 18.0f},
    {"ボロ水夫", "N_DamageA1", 0.0f},
    {"ボロ水夫", "N_DamageA1", 2.0f},
    {"ボロ水夫", "N_DamageA1", 4.0f},
    {"ボロ水夫", "N_DamageA1", 6.0f},
    {"ボロ水夫", "N_JumpA1", 0.0f},
    {"ボロ水夫", "N_JumpB1", 0.0f},
    {"エルモス", "N_AttackA1", 0.0f},
    {"エルモス", "N_AttackA1", 6.0f},
    {"エルモス", "N_AttackA1", 10.0f},
    {"エルモス", "N_AttackA1", 16.0f},
    {"エルモス", "N_ConfuseA1", 0.0f},
    {"エルモス", "N_ConfuseA1", 4.0f},
    {"エルモス", "N_ConfuseA1", 10.0f},
    {"エルモス", "N_ConfuseA1", 14.0f},
    {"エルモス", "N_ConfuseA1", 18.0f},
    {"エルモス", "N_ConfuseA1", 22.0f},
    {"エルモス", "N_ConfuseA1", 28.0f},
    {"エルモス", "N_WalkA1", 0.0f},
    {"エルモス", "N_WalkA1", 2.0f},
    {"エルモス", "N_WalkA1", 4.0f},
    {"エルモス", "N_WalkA1", 6.0f},
    {"エルモス", "N_WalkA1", 8.0f},
    {"エルモス", "N_WalkA1", 10.0f},
    {"エルモス", "N_WalkA1", 12.0f},
    {"エルモス", "N_WalkA1", 14.0f},
    {"エルモス", "N_WalkA1", 16.0f},
    {"エルモス", "N_WalkA1", 18.0f},
    {"軍団ザコ敵", "N_FightingA2", 0.0f},
    {"軍団ザコ敵", "N_FightingA2", 2.0f},
    {"軍団ザコ敵", "N_FightingA2", 4.0f},
    {"軍団ザコ敵", "N_FightingA2", 6.0f},
    {"軍団ザコ敵", "N_FightingA2", 8.0f},
    {"軍団ザコ敵", "N_FightingA2", 10.0f},
    {"軍団ザコ敵", "N_FightingA2", 12.0f},
    {"軍団ザコ敵", "N_FightingA2", 14.0f},
    {"軍団ザコ敵", "N_FightingA2", 16.0f},
    {"軍団ザコ敵", "N_FightingA2", 18.0f},
    {"軍団ザコ敵", "N_FallA1", 0.0f},
    {"軍団ザコ敵", "N_FallA1", 2.0f},
    {"軍団ザコ敵", "N_FallA1", 4.0f},
    {"軍団ザコ敵", "N_FallA1", 6.0f},
    {"軍団ザコ敵", "N_FallA1", 8.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 0.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 4.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 8.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 12.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 16.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 20.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 24.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 28.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 32.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 36.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 40.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 44.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 48.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 52.0f},
    {"軍団ザコ敵", "N_ConfuseA1", 56.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 0.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 2.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 4.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 6.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 8.0f},
    {"軍団ザコ敵", "N_Hanging_DamageA1", 10.0f},
    {"ボロ水夫", "N_GladB1", 0.0f},
    {"ボロ水夫", "N_GladB1", 4.0f},
    {"ボロ水夫", "N_GladB1", 8.0f},
    {"ボロ水夫", "N_GladB1", 12.0f},
    {"ボロ水夫", "N_GladB1", 16.0f},
    {"ボロ水夫", "N_HelpA1", 0.0f},
    {"ボロ水夫", "N_HelpA1", 4.0f},
    {"ボロ水夫", "N_HelpA1", 8.0f},
    {"ボロ水夫", "N_HelpA1", 12.0f},
    {"ボロ水夫", "N_WaitB1", 0.0f},
    {"ボロ水夫", "N_WaitB1", 4.0f},
    {"ボロ水夫", "N_WaitB1", 8.0f},
    {"ボロ水夫", "N_WaitB1", 12.0f},
    {"ボロ水夫", "N_WaitB1", 16.0f},
    {"ボロ水夫", "N_WaitB1", 20.0f},
    {"ボロ水夫", "N_WaitB1", 24.0f},
    {"ボロ水夫", "N_WaitB1", 28.0f},
    {"ボロ水夫", "N_WaitB1", 32.0f},
    {"ボロ水夫", "N_WaitB1", 36.0f},
    {nullptr, nullptr, 0.0f},
};

/**
 * Sets up the crowd of 305: Mario's double (0) and nine more (1 to 9), the sailors in the
 * sailors' motion, the second crowd and the minions, all hidden at first, without
 * their own behaviour; the motion overrides are cleared.
 */
static void nannpc_mode_setup() {
    wld::fld::nannpc::Setup(s_Entries, nullptr, nullptr, nullptr, CROWD_NPC_NUM);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    // FAKE: the game unrolls the first ten (Mario's double and his nine) and loops over the rest.
    // Each group keeps its own three ids: they live to the end of the function.
    wld::fld::nannpc::Id suifuId, suifuAnimeId, suifuFlagId;
#pragma clang loop unroll(full)
    for (s64 i = 0; i < 10; i++) {
        suifuId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(suifuId);
        suifuAnimeId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(suifuAnimeId, s_SuifuAnime1, -1.0f);
        suifuFlagId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(suifuFlagId, 0, 2);
        FindSuifu(i)->paper->flags &= ~1;
    }
    wld::fld::nannpc::Id crowdId, crowdAnimeId, crowdFlagId;
    for (s64 i = SUIFU_FIRST; i < SUIFU_END; i++) {
        crowdId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(crowdId);
        crowdAnimeId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(crowdAnimeId, s_SuifuAnime1, -1.0f);
        crowdFlagId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(crowdFlagId, 0, 2);
        FindSuifu(i)->paper->flags &= ~1;
    }
    wld::fld::nannpc::Id crowd2Id, crowd2AnimeId, crowd2FlagId;
    for (s64 i = CROWD2_FIRST; i < CROWD2_END; i++) {
        crowd2Id = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(crowd2Id);
        crowd2AnimeId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(crowd2AnimeId, s_Crowd2Anime, -1.0f);
        crowd2FlagId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(crowd2FlagId, 0, 2);
        FindSuifu(i)->paper->flags &= ~1;
    }
    wld::fld::nannpc::Id dai3Id, dai3AnimeId, dai3FlagId;
    for (s64 i = DAI3_FIRST; i < DAI3_END; i++) {
        dai3Id = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(dai3Id);
        dai3AnimeId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::SetAnimeTable(dai3AnimeId, s_Dai3AnimeAfford, -1.0f);
        dai3FlagId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(dai3FlagId, 0, 2);
        FindSuifu(i)->paper->flags &= ~1;
    }
    for (s32 i = 0; i < muj_00::OVERRIDE_HISTORY; i++) {
        muj_00::g_SuifuAnimeOverride[i] = nullptr;
    }
    for (s32 i = 0; i < muj_00::OVERRIDE_HISTORY; i++) {
        muj_00::g_Dai3AnimeOverride[i] = nullptr;
    }
    muj_00::g_Dai3Anime = 0;
    as::Context::current()->done();
}

/**
 * The sailors stop looking about and go back to their motion at a random step: facing the front
 * (1), the back (2), a random way (3), or as they were (any other `nCode`).
 */
static void suifu_kyorokyoro_end(s32 nCode) {
    if (nCode == 1) {
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = 90.0f;
        }
    } else if (nCode == 3) {
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = math::Randi(999) < 500 ? 90.0f : 270.0f;
        }
    } else if (nCode == 2) {
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = 270.0f;
        }
    } else {
        for (s32 i = SUIFU_FIRST; i < SUIFU_END; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
        }
    }
    as::Context::current()->done();
}

/** The matrix of the bone `name` of the ship's model in `cell`; false when there is none. */
static inline bool FindShipCell(wld::fld::mobj::Mobj* ship, const char* name, muj_00::ShipCell* cell) {
    wld::base::Model* model = ship->m_ModelLoads.m_Model.get();
    gfx::lct::Manager* locators = model->m_Objs.data()[model->m_CurrentObj]->obj->m_Locators.get();
    s32 bone = locators->findBoneIndex(name);
    if (bone >= 0 && bone < locators->m_Skeleton->GetBoneCount() &&
        locators->m_Skeleton->GetWorldMtxArray() != nullptr) {
        const nn::util::MatrixRowMajor4x3fType& m = locators->m_Skeleton->GetWorldMtxArray()[bone];
        cell->mtx._m.val[0] = m._m.val[0];
        cell->mtx._m.val[1] = m._m.val[1];
        cell->mtx._m.val[2] = m._m.val[2];
        cell->mtx._m.val[3] = m._m.val[3];
        return true;
    }
    return false;
}

/** The name of the ship's locator of row `row` (A, B, C...) and column `column`: "Lct_Sail<letter><n>". */
static inline std::string GetSailName(s32 row, s32 column) {
    return "Lct_Sail" + std::string("ABC").substr(row, 1) + std::to_string(column);
}

/**
 * Collects the cells of ship `ship` (2: Cortez's, 3: Lord Crump's): the matrices of its locators
 * "Lct_CharacterEvnt" (cell 0) and then, row by row, "Lct_Sail<letter><n>" for the ship's rows A, B, C... of
 * columns 1 to n; a missing one is the identity.
 */
void muj_00::CollectShipCells(wld::fld::mobj::MobjHandle ship, s32 kind, std::vector<ShipCell>* cells) {
    const ShipGrid& grid = g_ShipGrids[static_cast<u32>(kind)];
    cells->resize(grid.columns * grid.layers * grid.rows + 1);
    for (s32 row = 0; row < grid.rows; row++) {
        for (s32 column = 1; column <= grid.columns * grid.layers; column++) {
            wld::fld::mobj::Mobj* mobj = ship.get();
            s32 index = column + row * grid.layers * grid.columns;
            ShipCell* cell = &(*cells)[index];
            bool found;
            {
                std::string name = GetSailName(row, column);
                found = FindShipCell(mobj, name.c_str(), cell);
            }
            if (!found) {
                (*cells)[index].mtx = math::Mtx43::Identity();
            }
        }
    }
    if (!FindShipCell(ship.get(), "Lct_CharacterEvnt", &(*cells)[0])) {
        (*cells)[0].mtx = math::Mtx43::Identity();
    }
}

// The table the field's octant arctangent scales by.
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

/** The angle (0 to 360 degrees) of the direction (dx, dz), by the field's octant approximation. */
// FAKE: the `goto`s put the branch for dx >= 0 (dz >= 0 in the second half) between the rounding of the table
// index and its use, so that the two stay apart.
static inline f32 GetAngleXZ(f32 dx, f32 dz) {
    f32 ax = __builtin_fabsf(dx);
    f32 az = __builtin_fabsf(dz);
    f32 angle;
    f32 base;
    f32 t;
    s32 index;
    if (ax > az) {
        angle = (az / ax) * 45.0f;
        t = angle + angle;
        if (t >= 0.0f) {
            index = static_cast<s32>(t + 0.5f);
            goto scale_across;
        }
        index = -static_cast<s32>(0.5f - t);
        goto scale_across;
    right:
        base = 90.0f;
        if (dz >= 0.0f) {
            return angle + base;
        }
        return base - angle;
    scale_across:
        angle *= g_AtanOctantTable[index];
        if (dx >= 0.0f) {
            goto right;
        }
        base = 270.0f;
        if (dz >= 0.0f) {
            return base - angle;
        }
        return angle + base;
    }
    if (dz == 0.0f) {
        return 0.0f;
    }
    angle = (ax / az) * 45.0f;
    t = angle + angle;
    if (t >= 0.0f) {
        index = static_cast<s32>(t + 0.5f);
        goto scale_along;
    }
    index = -static_cast<s32>(0.5f - t);
    goto scale_along;
back:
    base = 180.0f;
    if (dx >= 0.0f) {
        return base - angle;
    }
    return angle + base;
scale_along:
    angle *= g_AtanOctantTable[index];
    if (dz >= 0.0f) {
        goto back;
    }
    if (dx >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

/**
 * The index in the cells of the first (or, with `third`, the third) corner of the triangle `cell` of the
 * ship `grid`.
 */
static inline s32 GetCellCorner(const muj_00::ShipGrid& grid, s32 cell, bool third) {
    s32 c = (cell >> 1) & 0x3f;
    s32 side = cell & 1;
    s32 colsMinus1 = grid.columns - 1;
    s32 stride = colsMinus1 * (grid.layers - 1);
    s32 row = c / stride;
    s32 rem = c % stride;
    s32 layer = rem / colsMinus1;
    s32 col = rem % colsMinus1;
    s32 base = (row * grid.layers + layer) * grid.columns;
    if (third) {
        return base + col + grid.columns + 1;
    }
    return base + col + (side ? 2 : 1);
}

/**
 * Where the crowd NPC of the array values `u`, `v`, `h` and `cell` stands (`pos`), facing (`dir`) and how
 * far it has come (`rate`); with the ships of `cells` and `others` by the action mode (g_ActionMode).
 * Returns the cell it stands in, or -1.
 */
s32 muj_00::GetCrowdPos(f32 u, f32 v, f32 h, s32 cell, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                        math::Vec3* pos, f32* dir, f32* rate) {
    if (cell < 0 || u < 0.0f || v < 0.0f || h < 0.0f) {
        *rate = 0.0f;
        if (cell >= 0) {
            *dir = -90.0f;
            *pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            return 0;
        }
        if (g_ActionMode != NanNpcActionMode_Event) {
            math::Vec3 delta;
            if (g_ActionMode == NanNpcActionMode_Default) {
                delta = (*cells)[0].mtx.Transform(math::Vec3(0.0f, 0.0f, 1.0f)) -
                        (*cells)[0].mtx.Transform(math::Vec3(0.0f, 0.0f, 0.0f));
            } else {
                delta = (*others)[0].mtx.Transform(math::Vec3(0.0f, 0.0f, 0.0f)) -
                        (*cells)[0].mtx.Transform(math::Vec3(0.0f, 0.0f, 0.0f));
            }
            if (!(delta.XZ_LengthSquared() <= 0.0f)) {
                *dir = GetAngleXZ(delta.get_x(), delta.get_z());
            } else {
                *dir = -90.0f;
            }
        }
        *pos = (*cells)[0].mtx.Transform(math::Vec3(u, v, h));
        return -cell;
    }

    const ShipGrid& grid = g_ShipGrids[(cell & 0x80) ? 3 : 2];
    math::Vec3 p0, p1, p2;
    s32 idx0 = GetCellCorner(grid, cell, false);
    const math::Vec3& zero0 = math::Vec3::Zero();
    p0 = (*cells)[idx0].mtx.Transform(zero0);
    // Worked out in place: the grid's columns and layers are read one after the other here, not both
    // up front as for the other two corners.
    s32 idx1;
    {
        s32 c = (cell >> 1) & 0x3f;
        s32 colsMinus1 = grid.columns - 1;
        s32 stride = colsMinus1 * (grid.layers - 1);
        s32 row = c / stride;
        s32 rem = c % stride;
        s32 layer = rem / colsMinus1;
        s32 col = rem % colsMinus1;
        idx1 = (row * grid.layers + layer) * grid.columns + col + ((cell & 1) ? grid.columns + 2 : 2);
    }
    const math::Vec3& zero1 = math::Vec3::Zero();
    p1 = (*cells)[idx1].mtx.Transform(zero1);
    s32 idx2 = GetCellCorner(grid, cell, true);
    const math::Vec3& zero2 = math::Vec3::Zero();
    math::Mtx43 third = (*cells)[idx2].mtx;
    p2 = third.Transform(zero2);
    math::Vec3 normal = (p1 - p0).Cross(p2 - p0);
    normal.Normalize();

    math::Mtx43 combined = (*cells)[idx0].mtx * u + (*cells)[idx1].mtx * v + third * h;

    f32 xzLen = normal.XZ_Length();
    if (!(xzLen <= 0.0f) || normal.get_y() != 0.0f) {
        *rate = GetAngleXZ(xzLen, -normal.get_y()) - 90.0f;
    } else {
        *rate = -90.0f;
    }
    if (!(normal.XZ_LengthSquared() <= 0.0f)) {
        *dir = GetAngleXZ(normal.get_x(), normal.get_z());
    } else {
        *dir = -90.0f;
    }

    // FAKE: the normal is copied by assignment, which clears its fourth lane again.
    math::Vec3 offset;
    offset = normal;
    *pos = combined.Transform(math::Vec3::Zero()) + offset * 0.8f;
    return 3;
}

/**
 * The position at `t` (0 to 1) of the leap of `npc` (its TobiWork: from m_From to m_To, up to m_Height at
 * m_Peak), on the rising and the falling eased curves; past the peak the NPC takes a random step of `anime`
 * (once).
 */
math::Vec3 muj_00::GetJumpPos(f32 t, wld::fld::nannpc::NanNpc* npc, const s16* anime) {
    TobiWork* tobi = static_cast<TobiWork*>(npc->userWork);
    f32 peak = tobi->m_Peak;
    // Whether the top comes in the first half of the leap.
    bool early = !(peak >= 0.5f);
    f32 side = early ? 1.0f - peak : peak;
    f32 inv_side = 1.0f - side;
    f32 y;
    if (t <= peak) {
        math::bezier::EasingParam rise(1, 2);
        f32 k;
        if (early) {
            f32 start = side - inv_side;
            f32 base = math::bezier::Evaluate<f32>(start, side, rise);
            k = (math::bezier::Evaluate<f32>(start + t, side, rise) - base) / (1.0f - base);
        } else {
            k = math::bezier::Evaluate<f32>(t, side, rise);
        }
        y = tobi->m_From.get_y() * (1.0f - k) + k * tobi->m_Height;
    } else {
        // Past the peak: the falling motion, once.
        const s16* cur = npc->animeTable;
        for (s32 i = 0; i < 256 && *cur != -1; ++i, ++cur) {}
        const s16* end = anime;
        for (s32 i = 0; i < 256 && *end != -1; ++i, ++end) {}
        if (cur != end) {
            SetRandomStep(npc, anime);
        }
        f32 peak2 = tobi->m_Peak;
        math::bezier::EasingParam fall(1, 1);
        f32 down = t - tobi->m_Peak;
        f32 k;
        if (peak2 < 0.5f) {
            k = math::bezier::Evaluate<f32>(down, side, fall);
        } else {
            f32 whole = math::bezier::Evaluate<f32>(inv_side, side, fall);
            k = math::bezier::Evaluate<f32>(down, side, fall) / whole;
        }
        y = tobi->m_Height * (1.0f - k) + k * tobi->m_To.get_y();
    }
    return math::Vec3((1.0f - t) * tobi->m_From.get_x() + t * tobi->m_To.get_x(), y,
                      (1.0f - t) * tobi->m_From.get_z() + t * tobi->m_To.get_z());
}

/**
 * The flying NPCs' motions by TobiWork::m_Group (the sailors, the Embers and the minions): attacking and hurt
 * while they wait, leaping off and landing (GetJumpPos); the Embers walk across in both.
 */
static s16 s_TobiSuifuAttack[] = {98, 98, 99, 99, 100, 100, 101, 101, 102, 102, 103, 103, 104, 104, 105, 105, 106, 106, 107, 107, -1};
static s16 s_TobiElmosAttack[] = {114, 114, 114, 114, 115, 115, 115, 115, 116, 116, 116, 116, 117, 117, 117, 117, -1};
static s16 s_TobiZakoAttack[] = {76, 76, 77, 77, 78, 78, 79, 79, 80, 80, 81, 81, 82, 82, 83, 83, 84, 84, 85, 85, 86, 86, 87, 87, 88, 88, -1};
static const s16* s_TobiAttackAnimes[3] = {s_TobiSuifuAttack, s_TobiElmosAttack, s_TobiZakoAttack};
static s16 s_TobiSuifuDamage[] = {108, 108, 109, 109, 110, 110, 111, 111, -1};
static s16 s_TobiElmosConfuse[] = {118, 118, 118, 118, 119, 119, 119, 119, 120, 120, 120, 120, 121, 121,
                                   121, 121, 122, 122, 122, 122, 123, 123, 123, 123, 124, 124, 124, 124, -1};
static s16 s_TobiZakoDamage[] = {89, 89, 90, 90, 91, 91, 92, 92, 93, 93, 94, 94, 95, 95, -1};
static const s16* s_TobiDamageAnimes[3] = {s_TobiSuifuDamage, s_TobiElmosConfuse, s_TobiZakoDamage};
static s16 s_TobiSuifuLeap[] = {112, 112, -1};
static s16 s_TobiElmosWalk[] = {125, 125, 126, 126, 127, 127, 128, 128, 129, 129, 130, 130, 131, 131, 132, 132, 133, 133, 134, 134, -1};
static s16 s_TobiZakoLeap[] = {96, 96, -1};
static s16 s_TobiSuifuLand[] = {113, 113, -1};
static s16 s_TobiZakoLand[] = {97, 97, -1};
static const s16* s_TobiLandAnimes[3] = {s_TobiSuifuLand, s_TobiElmosWalk, s_TobiZakoLand};
static const s16* s_TobiLeapAnimes[3] = {s_TobiSuifuLeap, s_TobiElmosWalk, s_TobiZakoLeap};

/** The end (-1) of the motion ids at `table`, looked for in at most 256 of them. */
static inline const s16* FindAnimeEnd(const s16* table) {
    const s16* end = table;
    for (s32 i = 0; i < 256 && *end != -1; ++i, ++end) {}
    return end;
}

/** Gives `npc` a random step of `table` unless it already steps through that sequence. */
static inline void ChangeAnime(wld::fld::nannpc::NanNpc* npc, const s16* table) {
    if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(table)) {
        SetRandomStep(npc, table);
    }
}

/** The frames of game time per frame of the running script's timer (as in the global natives). */
static inline f32 GetFrameRate() {
    as::Context* context = as::Context::running();
    return context->m_Timer != nullptr ? context->m_Timer->m_Rate
                                       : sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
}

/**
 * True when the camera avoidance is on (tobikakaru_avoid_camera_on) and `pos` is in front of the eye within
 * its radius of the line of sight.
 */
static inline bool IsInCameraWay(const math::Vec3& pos) {
    if (muj_00::g_AvoidCamera != true) {
        return false;
    }
    f32 radius = muj_00::g_AvoidRadius;
    if (pos == muj_00::g_AvoidEye) {
        return false;
    }
    f32 along = (pos - muj_00::g_AvoidEye).Dot(muj_00::g_AvoidDir);
    if (along <= 0.0f) {
        return false;
    }
    math::Vec3 offset = pos - (muj_00::g_AvoidEye + muj_00::g_AvoidDir * along);
    return offset.LengthSquared() <= radius * radius;
}

/** Sets the hurt flag of `tobi` once it has been at it 72 frames. */
static inline void UpdateHurt(muj_00::TobiWork* tobi) {
    if (!tobi->m_Hurt) {
        tobi->m_Hurt = sys::g_Counter - tobi->m_StartFrame > 71;
    }
}

/** The motions of a waiting NPC in the leap: attacking or hurt, half and half. */
static inline const s16* PickLeapWaitAnime(const muj_00::TobiWork* tobi) {
    return math::Randf(1.0f) < 0.5f ? s_TobiAttackAnimes[tobi->m_Group] : s_TobiDamageAnimes[tobi->m_Group];
}

/** The motions of a waiting NPC in the walk: hurt half the time, once it may be. */
static inline const s16* PickWalkWaitAnime(const muj_00::TobiWork* tobi) {
    const s16** tables;
    if (math::Randf(1.0f) < 0.5f) {
        tables = s_TobiAttackAnimes;
    } else {
        tables = tobi->m_Hurt ? s_TobiDamageAnimes : s_TobiAttackAnimes;
    }
    return tables[tobi->m_Group];
}

/** Puts the paper of `npc` upright again. */
static inline void ResetTilt(wld::fld::nannpc::NanNpc* npc) {
    npc->paper->rotX = 0.0f;
    npc->paper->rotZ = 0.0f;
    npc->paper->rotCenterX = 0.0f;
    npc->paper->rotCenterY = 0.0f;
    npc->paper->basePosX = 0.0f;
    npc->paper->basePosY = 0.0f;
}

/** Starts the walk of `npc` (the array index `i`) from `from` to `to`: 2 frames per unit. */
static inline void StartWalk(wld::fld::nannpc::NanNpc* npc, u32 i, const math::Vec3& from, const math::Vec3& to) {
    muj_00::TobiWork* work = static_cast<muj_00::TobiWork*>(npc->userWork);
    work->m_From = from;
    work->m_To = to;
    work->m_SwayPeriod = 30.0f;
    work->m_SwayPhase = static_cast<f32>(static_cast<s32>(i * 53 % 113)) / 114.0f;
    work->m_Timer = 0.0f;
    work->m_Duration = (work->m_To - work->m_From).Length() * 2.0f;
}

/** The height (0 to 1 and back) of a wave of `period` frames at `phase`. */
static inline f32 GetWave(f32 phase, f32 period) {
    math::bezier::EasingParam ease(math::bezier::CurveType_Sine, math::bezier::EaseType_EaseInOut);
    f32 x = 0.0f;
    if (!(phase < 0.0f)) {
        x = phase > period ? period : phase / period;
    }
    if (x < 0.5f) {
        return math::bezier::Evaluate<f32>(x, 0.5f, ease);
    }
    f32 top = math::bezier::Evaluate<f32>(0.5f, 0.5f, ease);
    return top - math::bezier::Evaluate<f32>(x - 0.5f, 0.5f, ease);
}

/**
 * The position at `t` (0 to 1) of the walk of `npc`: along the line from m_From to m_To, hopping (faded in
 * and out over 4 frames) unless the walk takes less than 8 frames.
 */
static inline math::Vec3 GetWalkPos(f32 t, wld::fld::nannpc::NanNpc* npc) {
    muj_00::TobiWork* work = static_cast<muj_00::TobiWork*>(npc->userWork);
    f32 hop = 0.0f;
    if (work->m_Duration >= 8.0f) {
        f32 now = work->m_Timer;
        f32 fade;
        if (now < 4.0f) {
            fade = now * 0.25f;
        } else {
            fade = 1.0f;
            if (now > work->m_Duration - 4.0f) {
                fade = (work->m_Duration - now) * 0.25f;
            }
        }
        f32 phase = std::fmodf(now + std::roundf(work->m_SwayPhase * work->m_SwayPeriod), work->m_SwayPeriod);
        f32 height = GetWave(phase, work->m_SwayPeriod);
        hop = fade * ((height - 0.5f) * 1.2f);
    }
    return math::Vec3(0.0f, hop, 0.0f) + (work->m_From * (1.0f - t) + work->m_To * t);
}

/**
 * Starts the leap of `npc` from `from` to `to`: its top is 15 above the higher end, and nearer the end the
 * more the leap climbs; 0.7 units per frame.
 */
static inline void StartLeap(wld::fld::nannpc::NanNpc* npc, const math::Vec3& from, const math::Vec3& to) {
    muj_00::TobiWork* work = static_cast<muj_00::TobiWork*>(npc->userWork);
    work->m_From = from;
    work->m_To = to;
    math::Vec3 span = work->m_To - work->m_From;
    f32 reach = math::Vec3(span.get_x(), 0.0f, span.get_z()).Length();
    f32 endY = work->m_To.get_y();
    f32 startY = work->m_From.get_y();
    f32 angle = GetAngleXZ(endY - startY, -reach);
    if (angle > 180.0f) {
        angle -= 360.0f;
    }
    f32 along = angle / 90.0f * 0.5f + 0.5f;
    work->m_Timer = 0.0f;
    // FAKE: three of the four products have names and `top` stands between them, which decides the order they
    // are made in.
    f32 rest = 1.0f - along;
    f32 toX = along * work->m_To.get_x();
    f32 top = std::fmax(startY, endY) + 15.0f;
    f32 fromX = rest * work->m_From.get_x();
    f32 fromZ = rest * work->m_From.get_z();
    math::Vec3 peak(toX + fromX, top, along * work->m_To.get_z() + fromZ);
    f32 rise = (peak - work->m_From).Length();
    f32 total = rise + (work->m_To - peak).Length();
    work->m_Duration = total / 0.7f;
    work->m_Height = top;
    work->m_Peak = rise / total;
}

/**
 * Places the crowd's NPCs `first` to `first + count - 1` from `array` (`len` floats per NPC): standing on or
 * between the ships of `cells` and `others` (GetCrowdPos), flying over in arcs (GetJumpPos) with the motions
 * `anime` and `anime2`, and the motion override history `override`.
 */
void muj_00::PlaceCrowd(CScriptArray& array, s32 len, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                        s32 first, s32 count, const s16* anime, const s16* anime2, const u16** override) {
    s64 begin = first;  // FAKE: widened ahead of the rates' test
    f32* rates = g_AdjustRates;
    bool adjusting = (rates[0] != 0.0f) | (rates[1] != 0.0f) | (rates[2] != 0.0f) | (rates[3] != 0.0f) |
                     (rates[4] != 0.0f);
    for (s64 n = 0; n < count; n++) {
        s64 index = begin + n;
        u32 i = static_cast<u32>(n);
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[index];
        if (static_cast<u32>(index - 10) >= 295) {
            npc->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            continue;
        }
        s32 base = (index - 10) * len;
        s32 cell = static_cast<s32>(*static_cast<f32*>(array.At(base)));
        f32 u = *static_cast<f32*>(array.At(base + 1));
        f32 v = *static_cast<f32*>(array.At(base + 2));
        f32 h = *static_cast<f32*>(array.At(base + 3));
        // The second crowd on the deck closes in on the event by the adjustment rates.
        if (adjusting && cell == -2 && static_cast<u32>(index - CROWD2_FIRST) < CROWD2_NUM) {
            s32 pick = i * 53 % 113 % 5;
            f32 nearU = u * 0.6f + 0.0f;
            f32 nearV = v * 0.6f + 6.0f;
            f32 nearH = h * 0.6f + 1.0f;
            f32 rate = rates[pick];
            f32 rest = 1.0f - rate;
            // FAKE: h's product has no name, which changes the order of the sums.
            nearU *= rate;
            nearV *= rate;
            u = nearU + u * rest;
            v = nearV + v * rest;
            h = nearH * rate + h * rest;
        }
        math::Vec3 pos(0.0f, 0.0f, 0.0f);
        f32 dir;
        f32 rate;
        s32 where = GetCrowdPos(u, v, h, cell, cells, others, &pos, &dir, &rate);
        if (where == NanNpcPhase_Ground) {
            if (g_ActionMode != NanNpcActionMode_Event) {
                if (g_ActionMode == NanNpcActionMode_Attack) {
                    muj_00::TobiWork* tobi = static_cast<muj_00::TobiWork*>(npc->userWork);
                    math::Vec3 seat(0.0f, 0.0f, 0.0f);
                    f32 seatDir;
                    f32 seatRate;
                    muj_00::GetCrowdPos(tobi->m_Param[0], tobi->m_Param[1], tobi->m_Param[2], tobi->m_Cell, others, cells, &seat,
                                        &seatDir, &seatRate);
                    s32 state = tobi->m_State;
                    switch (state) {
                    case muj_00::TOBI_START: {
                        // Drawn before the work is reset.
                        f32 chance = math::Randf(1.0f);
                        tobi->m_Timer = 0.0f;
                        if (chance < 0.5f) {
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 100.0f) * 2.0f + 80.0f;
                            tobi->m_State = muj_00::TOBI_WAIT;
                            ChangeAnime(npc, s_TobiAttackAnimes[tobi->m_Group]);
                        } else {
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 40.0f) * 2.0f;
                            tobi->m_State = muj_00::TOBI_WAIT;
                        }
                        break;
                    }
                    case muj_00::TOBI_WAIT:
                    case muj_00::TOBI_SEAT_WAIT: {
                        math::Vec3 at = state == muj_00::TOBI_WAIT ? pos : seat;
                        if (IsInCameraWay(at)) {
                            f32 left = tobi->m_Duration - tobi->m_Timer;
                            if (left > 90.0f) {
                                tobi->m_Timer += std::floor(left / 90.0f) * 90.0f;
                            }
                        }
                        f32 timer = GetFrameRate() + tobi->m_Timer;
                        f32 duration = tobi->m_Duration;
                        tobi->m_Timer = timer;
                        if (timer >= duration) {
                            tobi->m_Timer = duration;
                        } else if (timer >= 54.0f && std::floor((duration - (timer - GetFrameRate())) / 60.0f) >
                                                         std::floor((tobi->m_Duration - tobi->m_Timer) / 60.0f)) {
                            ChangeAnime(npc, PickLeapWaitAnime(tobi));
                        }
                        npc->dir = dir;
                        npc->pos = at;
                        if (timer >= duration) {
                            math::Vec3 to = state == muj_00::TOBI_WAIT ? seat : pos;
                            if (IsInCameraWay(to)) {
                                tobi->m_Timer = 0.0f;
                                tobi->m_Duration = std::floor(math::Randf(1.0f) * 120.0f) * 2.0f + 60.0f;
                                const s16* table = PickLeapWaitAnime(tobi);
                                if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(table)) {
                                    wld::fld::nannpc::SetAnimeTable(npc, table, -1.0f);
                                }
                                break;
                            }
                            StartLeap(npc, at, to);
                            tobi->m_State = state == muj_00::TOBI_WAIT ? muj_00::TOBI_GO : muj_00::TOBI_BACK;
                            ChangeAnime(npc, s_TobiLeapAnimes[tobi->m_Group]);
                        }
                        break;
                    }
                    case muj_00::TOBI_GO:
                    case muj_00::TOBI_BACK: {
                        f32 timer = GetFrameRate() + tobi->m_Timer;
                        tobi->m_Timer = timer;
                        f32 duration = tobi->m_Duration;
                        f32 t = timer;
                        if (timer >= duration) {
                            tobi->m_Timer = duration;
                            t = duration;
                        }
                        t /= duration;
                        // The arc of each way.
                        const f32* facing;
                        if (state == muj_00::TOBI_BACK) {
                            math::Vec3 next = muj_00::GetJumpPos(t, npc, s_TobiLandAnimes[tobi->m_Group]);
                            npc->pos = next;
                            facing = &seatDir;
                        } else {
                            math::Vec3 next = muj_00::GetJumpPos(t, npc, s_TobiLandAnimes[tobi->m_Group]);
                            npc->pos = next;
                            facing = &dir;
                        }
                        npc->dir = *facing;
                        if (timer >= duration) {
                            tobi->m_Timer = 0.0f;
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 120.0f) * 2.0f + 60.0f;
                            tobi->m_State = state == muj_00::TOBI_BACK ? muj_00::TOBI_WAIT : muj_00::TOBI_SEAT_WAIT;
                            ChangeAnime(npc, PickLeapWaitAnime(tobi));
                        }
                        break;
                    }
                    }
                    continue;
                }
                npc->dir = dir;
            }
            npc->pos = pos;
            // A motion of the override history, picked by the NPC.
            const s16* table = nullptr;
            if (override != nullptr) {
                u32 odd = i & 1;
                s32 pick = static_cast<s32>((i * 37 + 163) % 181 * odd +
                                            static_cast<s32>((179 - i) * 29 + 331) % 311 * (odd ^ 1)) % 11 + 1;
                table = reinterpret_cast<const s16*>(override[pick]);
            }
            // FAKE: `next`, so that both arms share one SetRandomStep.
            const s16* next = nullptr;
            if (table != nullptr) {
                if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(table)) {
                    next = table;
                }
            } else if (anime != nullptr) {
                if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(anime)) {
                    next = anime;
                }
            }
            if (next != nullptr) {
                SetRandomStep(npc, next);
            }
            ResetTilt(npc);
        } else if (where == NanNpcPhase_Floating) {
            if (g_ActionMode != NanNpcActionMode_Event) {
                if (g_ActionMode == NanNpcActionMode_Attack) {
                    muj_00::TobiWork* tobi = static_cast<muj_00::TobiWork*>(npc->userWork);
                    math::Vec3 seat(0.0f, 0.0f, 0.0f);
                    f32 seatDir;
                    f32 seatRate;
                    muj_00::GetCrowdPos(tobi->m_Param[0], tobi->m_Param[1], tobi->m_Param[2], tobi->m_Cell, others, cells, &seat,
                                        &seatDir, &seatRate);
                    s32 state = tobi->m_State;
                    switch (state) {
                    case muj_00::TOBI_START: {
                        // Drawn before the work is reset.
                        f32 chance = math::Randf(1.0f);
                        tobi->m_Timer = 0.0f;
                        tobi->m_Hurt = false;
                        tobi->m_StartFrame = sys::g_Counter;
                        if (chance < 0.5f) {
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 100.0f) * 2.0f + 80.0f;
                            tobi->m_State = muj_00::TOBI_WAIT;
                            ChangeAnime(npc, s_TobiAttackAnimes[tobi->m_Group]);
                        } else {
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 40.0f) * 2.0f;
                            tobi->m_State = muj_00::TOBI_WAIT;
                        }
                        break;
                    }
                    case muj_00::TOBI_WAIT:
                    case muj_00::TOBI_SEAT_WAIT: {
                        math::Vec3 at = state == muj_00::TOBI_WAIT ? pos : seat;
                        if (IsInCameraWay(at)) {
                            f32 left = tobi->m_Duration - tobi->m_Timer;
                            if (left > 90.0f) {
                                tobi->m_Timer += std::floor(left / 90.0f) * 90.0f;
                            }
                        }
                        f32 timer = GetFrameRate() + tobi->m_Timer;
                        f32 duration = tobi->m_Duration;
                        tobi->m_Timer = timer;
                        if (timer >= duration) {
                            tobi->m_Timer = duration;
                        } else if (timer >= 54.0f && std::floor((duration - (timer - GetFrameRate())) / 60.0f) >
                                                         std::floor((tobi->m_Duration - tobi->m_Timer) / 60.0f)) {
                            UpdateHurt(tobi);
                            ChangeAnime(npc, PickWalkWaitAnime(tobi));
                        }
                        npc->dir = dir;
                        npc->pos = at;
                        if (timer >= duration) {
                            math::Vec3 to = state == muj_00::TOBI_WAIT ? seat : pos;
                            if (IsInCameraWay(to)) {
                                tobi->m_Timer = 0.0f;
                                tobi->m_Duration = std::floor(math::Randf(1.0f) * 120.0f) * 2.0f + 60.0f;
                                UpdateHurt(tobi);
                                const s16* table = PickWalkWaitAnime(tobi);
                                if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(table)) {
                                    wld::fld::nannpc::SetAnimeTable(npc, table, -1.0f);
                                }
                                break;
                            }
                            StartWalk(npc, i, at, to);
                            tobi->m_State = state == muj_00::TOBI_WAIT ? muj_00::TOBI_GO : muj_00::TOBI_BACK;
                            ChangeAnime(npc, s_TobiLeapAnimes[tobi->m_Group]);
                        }
                        break;
                    }
                    case muj_00::TOBI_GO:
                    case muj_00::TOBI_BACK: {
                        f32 timer = GetFrameRate() + tobi->m_Timer;
                        tobi->m_Timer = timer;
                        f32 duration = tobi->m_Duration;
                        f32 t = timer;
                        if (timer >= duration) {
                            tobi->m_Timer = duration;
                            t = duration;
                        }
                        t /= duration;
                        // The arc of each way.
                        const f32* facing;
                        if (state == muj_00::TOBI_BACK) {
                            math::Vec3 next = GetWalkPos(t, npc);
                            npc->pos = next;
                            facing = &seatDir;
                        } else {
                            math::Vec3 next = GetWalkPos(t, npc);
                            npc->pos = next;
                            facing = &dir;
                        }
                        npc->dir = *facing;
                        if (timer >= duration) {
                            tobi->m_Timer = 0.0f;
                            tobi->m_Duration = std::floor(math::Randf(1.0f) * 120.0f) * 2.0f + 60.0f;
                            tobi->m_State = state == muj_00::TOBI_BACK ? muj_00::TOBI_WAIT : muj_00::TOBI_SEAT_WAIT;
                            UpdateHurt(tobi);
                            ChangeAnime(npc, PickWalkWaitAnime(tobi));
                        }
                        break;
                    }
                    }
                    continue;
                }
                npc->dir = dir;
            }
            npc->pos = pos;
            if (anime != nullptr) {
                ChangeAnime(npc, anime);
            }
            ResetTilt(npc);
        } else if (where == NanNpcPhase_Sail) {
            // In a cell of a ship: tilted with the deck, seen from the camera.
            npc->dir = dir;
            npc->pos = pos;
            if (anime2 != nullptr) {
                ChangeAnime(npc, anime2);
            }
            f32 angle = std::fmodf(wld::cam::GetCamera()->m_View->m_RotDeg._v[1] - (180.0f - npc->dir), 360.0f);
            angle = std::fmodf(angle + 360.0f, 360.0f) + 0.0f;
            if (angle > 180.0f) {
                angle -= 360.0f;
            }
            angle = __builtin_fabsf(angle);
            if (angle > 90.0f) {
                angle = 180.0f - angle;
            }
            f32 rotX = rate * (1.0f - angle / 90.0f);
            f32 rotZ = rate * (angle / 90.0f);
            npc->paper->rotX = rotX;
            npc->paper->rotZ = rotZ;
            npc->paper->rotCenterX = 0.8f;
            npc->paper->rotCenterY = 3.0f;
            npc->paper->basePosX = 0.8f;
            npc->paper->basePosY = 3.0f;
            continue;
        } else {
            npc->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            continue;
        }
    }
}

    /**
     * The crowd's frame: the three crowds placed clear of the two ships, and the override and adjustment
     * histories moved on by one frame.
     */
    static void nannpc_main_func(CScriptArray& nannpc_array, s32 nannpc_array_len) {
        std::vector<muj_00::ShipCell> crtz;
        bool noCrtz = true;
        {
            wld::fld::mobj::MobjHandle crtzShip =
                wld::fld::mobj::GetHandle("Mobj_ShipCRTZ", wld::fld::mobj::MobjHandle(nullptr));
            if (crtzShip.get() != nullptr) {
                muj_00::CollectShipCells(wld::fld::mobj::MobjHandle(crtzShip.get()), 2, &crtz);
                noCrtz = false;
            }
        }
        std::vector<muj_00::ShipCell> pkd;
        bool noPkd = true;
        {
            wld::fld::mobj::MobjHandle pkdShip =
                wld::fld::mobj::GetHandle("Mobj_ShipPKD", wld::fld::mobj::MobjHandle(nullptr));
            if (pkdShip.get() != nullptr) {
                muj_00::CollectShipCells(wld::fld::mobj::MobjHandle(pkdShip.get()), 3, &pkd);
                noPkd = false;
            }
        }
        std::memmove(&muj_00::g_SuifuAnimeOverride[1], &muj_00::g_SuifuAnimeOverride[0],
                     sizeof(muj_00::g_SuifuAnimeOverride) - sizeof(muj_00::g_SuifuAnimeOverride[0]));
        std::memmove(&muj_00::g_Dai3AnimeOverride[1], &muj_00::g_Dai3AnimeOverride[0],
                     sizeof(muj_00::g_Dai3AnimeOverride) - sizeof(muj_00::g_Dai3AnimeOverride[0]));
        if (!noCrtz & !noPkd) {
            muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &crtz, &pkd, SUIFU_FIRST, SUIFU_NUM, s_SuifuAnime1, s_SuifuAnime1,
                               muj_00::g_SuifuAnimeOverride);
            muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &crtz, &pkd, CROWD2_FIRST, CROWD2_NUM, s_Crowd2Anime, s_Crowd2Anime,
                               nullptr);
            u32 dai3 = muj_00::g_Dai3Anime;
            muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &pkd, &crtz, DAI3_FIRST, DAI3_NUM,
                               s_Dai3Animes[dai3], s_Dai3Animes2[dai3],
                               muj_00::g_Dai3AnimeOverride);
        }
        f32* rates = muj_00::g_AdjustRates;
        if (rates[0] != 0.0f || rates[1] != 0.0f || rates[2] != 0.0f || rates[3] != 0.0f || rates[4] != 0.0f) {
            std::memmove(&rates[1], &rates[0], sizeof(f32) * 4);
        }
    }

    /**
     * Gives each NPC of the three crowds its flying work, with four values per NPC from `nannpc_array2`
     * (`nannpc_array_len` floats per NPC): its wait and three parameters.
     */
    static void tobikakaru_init(CScriptArray& nannpc_array2, s32 nannpc_array_len) {
        muj_00::TobiWork* tobi = static_cast<muj_00::TobiWork*>(g_ScriptAllocator.Allocate(0x7260, 0x20));
        muj_00::g_TobiWork = tobi;
        muj_00::g_AvoidCamera = false;
        // The three groups of NPCs read their rows of the array in turn.
        auto initGroup = [&](s64 group, s32 first, s32 count, u32 start) {
            for (s32 i = 0; i < count; i++, tobi++) {
                wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[first + i];
                u32 k = start + i * nannpc_array_len;
                npc->mode = 0;
                npc->userWork = tobi;
                tobi->m_Group = group;
                tobi->m_State = muj_00::TOBI_START;
                tobi->m_Cell = static_cast<s32>(*static_cast<f32*>(nannpc_array2.At(k)));
                tobi->m_Param[0] = *static_cast<f32*>(nannpc_array2.At(k + 1));
                tobi->m_Param[1] = *static_cast<f32*>(nannpc_array2.At(k + 2));
                tobi->m_Param[2] = *static_cast<f32*>(nannpc_array2.At(k + 3));
            }
        };
        initGroup(0, SUIFU_FIRST, SUIFU_NUM, 0);
        initGroup(1, CROWD2_FIRST, CROWD2_NUM, nannpc_array_len * SUIFU_NUM);
        initGroup(2, DAI3_FIRST, DAI3_NUM, nannpc_array_len * (SUIFU_NUM + CROWD2_NUM));
    }

    /**
     * The crowds land: the sailors and the minions stop flying and take a random step of their motions, the
     * second crowd only stops.
     */
    static void tobikakaru_end() {
        for (s32 i = 0; i < SUIFU_NUM; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[SUIFU_FIRST + i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
        }
        for (s32 i = 0; i < CROWD2_NUM; i++) {
            wld::fld::nannpc::g_Work.table[CROWD2_FIRST + i].update = nullptr;
        }
        for (s32 i = 0; i < DAI3_NUM; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[DAI3_FIRST + i];
            npc->update = nullptr;
            SetRandomStep(npc, s_Dai3AnimeAfford);
        }
    }

    /**
     * A sailor looking about: in mode 1 or 2 it takes a random step of that motion, then (mode 101) it turns
     * round every 21 to 42 frames.
     */
    static void suifu_update(wld::fld::nannpc::NanNpc* npc) {
        switch (npc->mode) {
        case 0:
            npc->mode = 101;
            npc->lag = math::Randf(30.0f);
            return;
        case 1:
            SetRandomStep(npc, s_SuifuAnime1);
            npc->mode = 101;
            npc->lag = math::Randf(30.0f);
            return;
        case 2:
            SetRandomStep(npc, s_SuifuAnime2);
            npc->mode = 101;
            npc->lag = math::Randf(30.0f);
            return;
        default:
            npc->lag = npc->lag - pouch::g_PouchData->fieldTimeStep;
            if (npc->lag <= 0.0f) {
                npc->lag = math::Randf(21.0f) + 21.0f;
                f32 dir = npc->dir <= 180.0f ? 270.0f : 90.0f;
                if (!(npc->dir >= 0.0f)) {
                    dir = 90.0f;
                }
                npc->dir = dir;
            }
            return;
        }
    }

    /** The script API of namespace `muj_00`. */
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
    // The kinds 0 and 1 have no cells.
    namespace muj_00 {
    __attribute__((visibility("hidden"))) ShipGrid g_ShipGrids[4] = {ShipGrid(0, 0, 0), ShipGrid(0, 0, 0), ShipGrid(4, 9, 2),
                                                                     ShipGrid(5, 2, 3)};
    }  // namespace muj_00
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
