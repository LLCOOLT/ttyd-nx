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
#include "wld/fld/nannpc.h"
#include "math/bezier.h"
#include "math/math.h"
#include "math/matrix.h"
#include <random>
#include <string>

// The update of a sailor (0x7100a45df0).
static void suifu_update(wld::fld::nannpc::NanNpc* npc);

namespace muj_00 {

// The state of the crowd of NPCs on the ship deck. Hidden: the crowd's update, not decompiled yet,
// is in this file in main.
extern __attribute__((visibility("hidden"))) s32 g_ActionMode;     // 0x710260b480
extern __attribute__((visibility("hidden"))) s32 g_Dai3Anime;      // 0x710260b908: 0 afford, 1 fighting, 2 loser
// The motion sequences that replace the minions' and the sailors' own (null: their default), as
// set over the last frames: nannpc_main_func shifts each list by one every frame, [0] the newest.
const s32 OVERRIDE_HISTORY = 12;
extern __attribute__((visibility("hidden"))) const u16* g_Dai3AnimeOverride[OVERRIDE_HISTORY];   // 0x710260b8a8
extern __attribute__((visibility("hidden"))) const u16* g_SuifuAnimeOverride[OVERRIDE_HISTORY];  // 0x710260b848
extern __attribute__((visibility("hidden"))) bool g_AvoidCamera;   // 0x710260b44c
extern __attribute__((visibility("hidden"))) f32 g_AvoidRadius;    // 0x710260b448
// FAKE: `used` keeps the stores while the camera code that reads them is not written (0x710260b920, 0x710260b930).
__attribute__((used)) math::Vec3 g_AvoidEye;
__attribute__((used)) math::Vec3 g_AvoidDir;
// The adjustment rates of the five crowds of Elmos' followers.
extern __attribute__((visibility("hidden"))) f32 g_AdjustRates[5];  // 0x710260b130
// The point the sailors' places are measured from (0x710260b120).
extern __attribute__((visibility("hidden"))) math::Vec3 g_SuifuOrigin;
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

static void SetRandomStep(wld::fld::nannpc::NanNpc* npc, const s16* table);

// Starts the sailors (the crowd's NPCs 10 to 104) at once in the motion sequence `anime` (1 to 3),
// each at a random step; any other value only stops their own behaviour.
// 0x7100a40010
static void suifu_set_anime(s32 anime) {
    switch (anime) {
    case 1:
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
        }
        break;
    case 2:
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime2);
        }
        break;
    case 3:
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime3);
        }
        break;
    default:
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->mode = 0;
            npc->update = nullptr;
        }
        break;
    }
    as::Context::current()->done();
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
        muj_00::g_Dai3AnimeOverride[0] = s_Dai3FallAnime;
    }
    as::Context::current()->done();
}

static void nannpc_change_anime_suifu_glad(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride[0] = s_SuifuGladAnime;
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
        muj_00::g_Dai3AnimeOverride[0] = nullptr;
    }
    as::Context::current()->done();
}

static void nannpc_change_anime_suifu_default(s32 phase) {
    if (phase == 1) {
        muj_00::g_SuifuAnimeOverride[0] = nullptr;
    }
    as::Context::current()->done();
}

// The places of the sailors (the crowd's NPCs 10 to 104), in tenths from muj_00::g_SuifuOrigin,
// and their directions.
struct SuifuPlace {
    f32 x, y, z;
    f32 dir;
};
static const SuifuPlace s_SuifuPlaces[95] = {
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

// The crowd NPC named by `index` ("%06x"), searched in the table without an end check.
static wld::fld::nannpc::NanNpc* FindSuifu(s64 index) {
    wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
    s32 i = 0;
    do {
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", static_cast<s32>(index));
    } while (std::strcmp(table[i++].name, wld::fld::nannpc::g_NameBuffer) != 0);
    return &table[i - 1];
}

// Places the sailors on the deck, pushing each other apart, and sizes them and Mario's double
// (NPC 0).
// 0x7100a3f4f0
static void muj_00_suifu_random_sub() {
    wld::fld::nannpc::g_Work.subFunc = wld::fld::nannpc::Separate;
    for (s64 i = 10; i < 105; i++) {
        const SuifuPlace& place = s_SuifuPlaces[i - 10];
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        f32 x = place.x * 0.1f + muj_00::g_SuifuOrigin.get_x();
        npc->pos.set_x(x);
        npc->prevPos.set_x(x);
        f32 y = place.y * 0.1f + muj_00::g_SuifuOrigin.get_y();
        npc->pos.set_y(y);
        npc->prevPos.set_y(y);
        f32 z = place.z * 0.1f + muj_00::g_SuifuOrigin.get_z();
        npc->pos.set_z(z);
        npc->prevPos.set_z(z);
        npc->dir = place.dir;
        wld::fld::nannpc::Id flag = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(flag, 1, 2);
        FindSuifu(i)->paper->flags |= 1;
        wld::fld::nannpc::Id separate = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(separate, 0, 4);
        wld::fld::nannpc::Paper* paper = FindSuifu(i)->paper;
        paper->flags |= 0x10;
        paper->shadowY = 3.5f;
        wld::fld::nannpc::Id size = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetSize(size, 3.0f, 1.5f);
    }
    wld::fld::nannpc::Id first = {wld::fld::nannpc::ID_INDEX, {0}};
    wld::fld::nannpc::SetNFlag(first, 0, 4);
    wld::fld::nannpc::Id size = {wld::fld::nannpc::ID_INDEX, {0}};
    wld::fld::nannpc::SetSize(size, 3.0f, 2.0f);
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

namespace muj_00 {

// One cell of a ship (0x40 bytes): the matrix of one of its locators (CollectShipCells).
struct ShipCell {
    math::Mtx44 mtx;
};

// The layout of a ship's cells (0xc bytes): rows of `layers` x `columns` cells (0x710260b450, by
// ship kind).
struct ShipGrid {
    s32 columns;
    s32 layers;
    s32 rows;
};
extern __attribute__((visibility("hidden"))) ShipGrid g_ShipGrids[4];

// Collects the cells of ship `ship` (2: Cortez's, 3: the Pirate King's), and places the crowd's
// NPCs `first` to `first + count - 1` from `array` (`len` floats per NPC) clear of the ships, with
// the motion tables and the override history.
void CollectShipCells(wld::fld::mobj::MobjHandle ship, s32 kind, std::vector<ShipCell>* cells);
void PlaceCrowd(CScriptArray& array, s32 len, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                s32 first, s32 count, const s16* anime, const s16* anime2, const u16** override);
// A crowd NPC's place from its array values (PlaceCrowd), and a flying NPC's place along its arc.
s32 GetCrowdPos(f32 u, f32 v, f32 h, s32 cell, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                math::Vec3* pos, f32* dir, f32* rate);
math::Vec3 GetJumpPos(f32 t, wld::fld::nannpc::NanNpc* npc, const s16* anime);

// The work of one NPC flying at the ship (tobikakaru_init; 0x60 bytes).
struct TobiWork {
    s64 m_Group;  // 0x0: 0 the sailors, 1 the second crowd, 2 the minions
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_From;  // 0x10: where the leap starts (GetJumpPos)
    math::Vec3 m_To;    // 0x20: and ends
    f32 m_Height;       // 0x30: the height of its top
    f32 m_Peak;         // 0x34: when (0 to 1) it reaches the top
    u8 pad_38[0x48 - 0x38];
    s32 m_Wait;   // 0x48
    f32 m_Param[3];  // 0x4c: the array's next three values
    u8 pad_58[0x60 - 0x58];
};
static_assert(sizeof(TobiWork) == 0x60, "TobiWork layout");

// The flying NPCs' works (0x710260b910; 305 of them from the script allocator).
extern __attribute__((visibility("hidden"))) TobiWork* g_TobiWork;

}  // namespace muj_00

// The motions of the second crowd (NPCs 105 to 204) and of the minions (205 to 304) by
// g_Dai3Anime (0x7100f00022, 0x7100f00170, 0x7100f001f8).
static const s16 s_Crowd2Anime[] = {24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, -1};
static const s16 s_Dai3AnimeAfford[] = {34, 34, 34, 35, 35, 35, 36, 36, 36, 37, 37, 37, 38, 38,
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
static const s16* const s_Dai3Animes2[3] = {s_Dai3Anime2Afford, s_Dai3Anime2Afford, s_Dai3Anime2Loser};

// Gives `npc` a random step of `table` (ids ended by -1), or none for an empty table.
static void SetRandomStep(wld::fld::nannpc::NanNpc* npc, const s16* table) {
    s32 count = -1;
    const s16* step = table;
    do {
        count++;
    } while (*step++ != -1);
    if (count != 0) {
        npc->animeNum = 1;
        f32 fcount = static_cast<f32>(count);
        table += static_cast<s32>(math::Randf(1.0f) * fcount);
    } else {
        table = nullptr;
        npc->animeNum = 0;
    }
    npc->animeTable = table;
}

// The crowd's models: the sailors', Elmos' and the minions' motions (0x7100efede8).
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

// Sets up the crowd of 305: Mario's double (0) and nine more (1 to 9), the sailors (10 to 104)
// in the sailors' motion, the second crowd (105 to 204) and the minions (205 to 304), all hidden
// at first, without their own behaviour; the motion overrides are cleared.
static inline __attribute__((always_inline)) void SetupNanNpcGroup(s32 first, s32 end, const s16* anime) {
    for (s64 i = first; i < end; i++) {
        wld::fld::nannpc::Id id = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(id);
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::Id animId = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetAnimeTable(animId, anime, -1.0f);
        wld::fld::nannpc::Id flag = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetNFlag(flag, 0, 2);
        FindSuifu(i)->paper->flags &= ~1;
    }
}

// 0x7100a3eb00
static void nannpc_mode_setup() {
    wld::fld::nannpc::Setup(s_Entries, nullptr, nullptr, nullptr, 305);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    SetupNanNpcGroup(0, 105, s_SuifuAnime1);
    SetupNanNpcGroup(105, 205, s_Crowd2Anime);
    SetupNanNpcGroup(205, 305, s_Dai3AnimeAfford);
    for (s32 i = 0; i < muj_00::OVERRIDE_HISTORY; i++) {
        muj_00::g_SuifuAnimeOverride[i] = nullptr;
    }
    muj_00::g_Dai3Anime = 0;
    for (s32 i = 0; i < muj_00::OVERRIDE_HISTORY; i++) {
        muj_00::g_Dai3AnimeOverride[i] = nullptr;
    }
    as::Context::current()->done();
}

// The sailors (10 to 104) stop looking about and go back to their motion at a random step:
// facing the front (1), the back (2), a random way (3), or as they were (any other `nCode`).
// 0x7100a3f9c0
static void suifu_kyorokyoro_end(s32 nCode) {
    if (nCode == 1) {
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = 90.0f;
        }
    } else if (nCode == 3) {
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine) > 499 ? 270.0f : 90.0f;
        }
    } else if (nCode == 2) {
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
            npc->dir = 270.0f;
        }
    } else {
        for (s32 i = 10; i < 105; i++) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
            npc->update = nullptr;
            SetRandomStep(npc, s_SuifuAnime1);
        }
    }
    as::Context::current()->done();
}

// The matrix of the bone `name` of the ship's model in `cell`; false when there is none.
static inline bool FindShipCell(wld::fld::mobj::Mobj* ship, const char* name, muj_00::ShipCell* cell) {
    // TODO: the ship's model (Mobj::m_Model, 0x7d0) gives its current object (base::Model 0xf8
    // indexing the array at 0x100), whose object at 0x7b0 holds at 8 the skeleton the bone is
    // looked up in (gfx::lct::FindBoneIndex) and its matrices (0x40 bytes each at 0x20, the count
    // a u16 at 0x50). Not mapped.
    (void)ship;
    (void)name;
    (void)cell;
    return false;
}

// Collects the cells of ship `ship` (2: Cortez's, 3: the Pirate King's): the matrices of its
// locators "Lct_CharacterEvnt" (cell 0) and then, row by row, "Lct_<letter><n>" for the ship's
// rows A, B, C... of columns 1 to n; a missing one is the identity.
// 0x7100a406e0
void muj_00::CollectShipCells(wld::fld::mobj::MobjHandle ship, s32 kind, std::vector<ShipCell>* cells) {
    const ShipGrid& grid = g_ShipGrids[kind];
    cells->resize(static_cast<size_t>(grid.columns * grid.layers * grid.rows) + 1);
    for (s32 row = 0; row < grid.rows; row++) {
        for (s32 column = 1; column <= grid.layers * grid.columns; column++) {
            std::string letter(std::string("ABC"), row, 1);
            std::string name = "Lct_" + (letter + std::to_string(column));
            s32 index = column + row * grid.layers * grid.columns;
            if (!FindShipCell(ship.get(), name.c_str(), &(*cells)[index])) {
                (*cells)[index].mtx = math::Mtx44::Identity();
            }
        }
    }
    if (!FindShipCell(ship.get(), "Lct_CharacterEvnt", &(*cells)[0])) {
        (*cells)[0].mtx = math::Mtx44::Identity();
    }
}

// Where the crowd NPC of the array values `u`, `v`, `h` and `cell` stands (`pos`), facing
// (`dir`) and how far it has come (`rate`); with the ships of `cells` and `others` by the action
// mode (g_ActionMode). Returns the cell it stands in, or -1.
// 0x7100a40d80
s32 muj_00::GetCrowdPos(f32 u, f32 v, f32 h, s32 cell, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                        math::Vec3* pos, f32* dir, f32* rate) {
    if (cell < 0 || u < 0.0f || v < 0.0f || h < 0.0f) {
        *rate = 0.0f;
        if (cell < 0) {
            *dir = -90.0f;
            *pos = math::Vec3::Zero();
            return 0;
        }
        if (g_ActionMode != 3) {
            math::Vec3 delta;
            if (g_ActionMode == 0) {
                delta = math::Vec3((*cells)[0].mtx.Transform(math::Vec4(0.0f, 0.0f, 1.0f, 1.0f))._v) -
                        math::Vec3((*cells)[0].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v);
            } else {
                delta = math::Vec3((*others)[0].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v) -
                        math::Vec3((*cells)[0].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v);
            }
            if (delta.get_x() == 0.0f && delta.get_z() == 0.0f) {
                *dir = -90.0f;
            } else {
                *dir = math::Atan2Deg(delta.get_z(), delta.get_x());
            }
        }
        *pos = math::Vec3((*cells)[0].mtx.Transform(math::Vec4(u, v, h, 1.0f))._v);
        return -cell;
    }

    const ShipGrid& grid = g_ShipGrids[(cell & 0x80) ? 3 : 2];
    s32 c = (cell >> 1) & 0x3f;
    s32 side = cell & 1;
    s32 colsMinus1 = grid.columns - 1;
    s32 stride = colsMinus1 * (grid.layers - 1);
    s32 row = c / stride;
    s32 rem = c % stride;
    s32 layer = rem / colsMinus1;
    s32 col = rem % colsMinus1;
    s32 base = (row * grid.layers + layer) * grid.columns + col;
    s32 idx0 = base + (side ? 2 : 1);
    s32 idx1 = base + (side ? grid.columns + 2 : 2);
    s32 idx2 = base + grid.columns + 1;

    math::Vec3 p0((*cells)[idx0].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v);
    math::Vec3 p1((*cells)[idx1].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v);
    math::Vec3 p2((*cells)[idx2].mtx.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v);
    math::Vec3 normal = (p1 - p0).Cross(p2 - p0);
    normal.Normalize();

    f32 xzSq = normal.get_x() * normal.get_x() + normal.get_z() * normal.get_z();
    if (xzSq > 0.0f || normal.get_y() != 0.0f) {
        *rate = math::Atan2Deg(normal.get_y(), std::sqrtf(xzSq)) - 90.0f;
    } else {
        *rate = -90.0f;
    }
    if (normal.get_x() == 0.0f && normal.get_z() == 0.0f) {
        *dir = -90.0f;
    } else {
        *dir = math::Atan2Deg(normal.get_z(), normal.get_x());
    }

    math::Mtx44 combined;
    combined._m.val[0] = (*cells)[idx0].mtx._m.val[0] * u + (*cells)[idx1].mtx._m.val[0] * v +
                         (*cells)[idx2].mtx._m.val[0] * h;
    combined._m.val[1] = (*cells)[idx0].mtx._m.val[1] * u + (*cells)[idx1].mtx._m.val[1] * v +
                         (*cells)[idx2].mtx._m.val[1] * h;
    combined._m.val[2] = (*cells)[idx0].mtx._m.val[2] * u + (*cells)[idx1].mtx._m.val[2] * v +
                         (*cells)[idx2].mtx._m.val[2] * h;
    combined._m.val[3] = (*cells)[idx0].mtx._m.val[3] * u + (*cells)[idx1].mtx._m.val[3] * v +
                         (*cells)[idx2].mtx._m.val[3] * h;
    *pos = math::Vec3(combined.Transform(math::Vec4(0.0f, 0.0f, 0.0f, 1.0f))._v) + normal * 0.8f;
    return 3;
}

// The position at `t` (0 to 1) of the leap of `npc` (its TobiWork: from m_From to m_To, up to
// m_Height at m_Peak), on the rising and the falling eased curves; past the peak the NPC takes
// a random step of `anime` (once).
// 0x7100a417b0
math::Vec3 muj_00::GetJumpPos(f32 t, wld::fld::nannpc::NanNpc* npc, const s16* anime) {
    TobiWork* tobi = static_cast<TobiWork*>(npc->userWork);
    f32 peak = tobi->m_Peak;
    f32 side = peak < 0.5f ? 1.0f - peak : peak;
    f32 inv_side = 1.0f - side;
    f32 y;
    if (t <= peak) {
        math::bezier::EasingParam rise(1, 2);
        f32 k;
        if (peak < 0.5f) {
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

// Places the crowd's NPCs `first` to `first + count - 1` from `array` (`len` floats per NPC):
// standing on or between the ships of `cells` and `others` (GetCrowdPos), flying over in arcs
// (GetJumpPos) with the motions `anime` and `anime2`, and the motion override history
// `override`.
// 0x7100a41b50
void muj_00::PlaceCrowd(CScriptArray& array, s32 len, std::vector<ShipCell>* cells, std::vector<ShipCell>* others,
                        s32 first, s32 count, const s16* anime, const s16* anime2, const u16** override) {
    // TODO: about 14 KB of main: for each NPC its four array values (CScriptArray::At) give its
    // cell and place (GetCrowdPos); by g_ActionMode it waits, looks at the ships, attacks
    // (flying over with GetJumpPos while avoiding the camera, g_AvoidCamera) or follows the
    // event; the motion is SetAnimeTable's (0x710045ce60) of `anime`, `anime2` or the override,
    // turned by fmodf of its direction; nannpc NFlag and paper flags as it lands.
    (void)array;
    (void)len;
    (void)cells;
    (void)others;
    (void)first;
    (void)count;
    (void)anime;
    (void)anime2;
    (void)override;
}

// The crowd's frame: the three crowds placed clear of the two ships, and the override and
// adjustment histories moved on by one frame.
// 0x7100a45510
static void nannpc_main_func(CScriptArray& nannpc_array, s32 nannpc_array_len) {
    std::vector<muj_00::ShipCell> crtz;
    bool noCrtz = true;
    wld::fld::mobj::MobjHandle crtzShip =
        wld::fld::mobj::GetHandle("Mobj_ShipCRTZ", wld::fld::mobj::MobjHandle(nullptr));
    if (crtzShip.get() != nullptr) {
        muj_00::CollectShipCells(wld::fld::mobj::MobjHandle(crtzShip.get()), 2, &crtz);
        noCrtz = false;
    }
    std::vector<muj_00::ShipCell> pkd;
    bool noPkd = true;
    wld::fld::mobj::MobjHandle pkdShip =
        wld::fld::mobj::GetHandle("Mobj_ShipPKD", wld::fld::mobj::MobjHandle(nullptr));
    if (pkdShip.get() != nullptr) {
        muj_00::CollectShipCells(wld::fld::mobj::MobjHandle(pkdShip.get()), 3, &pkd);
        noPkd = false;
    }
    std::memmove(&muj_00::g_SuifuAnimeOverride[1], &muj_00::g_SuifuAnimeOverride[0],
                 sizeof(muj_00::g_SuifuAnimeOverride) - sizeof(muj_00::g_SuifuAnimeOverride[0]));
    std::memmove(&muj_00::g_Dai3AnimeOverride[1], &muj_00::g_Dai3AnimeOverride[0],
                 sizeof(muj_00::g_Dai3AnimeOverride) - sizeof(muj_00::g_Dai3AnimeOverride[0]));
    if (!noCrtz && !noPkd) {
        muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &crtz, &pkd, 10, 95, s_SuifuAnime1, s_SuifuAnime1,
                           muj_00::g_SuifuAnimeOverride);
        muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &crtz, &pkd, 105, 100, s_Crowd2Anime, s_Crowd2Anime,
                           nullptr);
        muj_00::PlaceCrowd(nannpc_array, nannpc_array_len, &pkd, &crtz, 205, 100,
                           s_Dai3Animes[muj_00::g_Dai3Anime], s_Dai3Animes2[muj_00::g_Dai3Anime],
                           muj_00::g_Dai3AnimeOverride);
    }
    f32* rates = muj_00::g_AdjustRates;
    if (rates[0] != 0.0f || rates[1] != 0.0f || rates[2] != 0.0f || rates[3] != 0.0f || rates[4] != 0.0f) {
        rates[4] = rates[3];
        rates[3] = rates[2];
        rates[2] = rates[1];
        rates[1] = rates[0];
    }
}

// Gives each NPC of the three crowds its flying work, with four values per NPC from
// `nannpc_array2` (`nannpc_array_len` floats per NPC): its wait and three parameters.
// 0x7100a45890
static void tobikakaru_init(CScriptArray& nannpc_array2, s32 nannpc_array_len) {
    muj_00::TobiWork* tobi = static_cast<muj_00::TobiWork*>(g_ScriptAllocator.Allocate(0x7260, 0x20));
    muj_00::g_AvoidCamera = false;
    muj_00::g_TobiWork = tobi;
    struct Group {
        s32 first;
        s32 count;
        u32 start;
    };
    const Group groups[3] = {
        {10, 95, 0},
        {105, 100, static_cast<u32>(nannpc_array_len * 95)},
        {205, 100, static_cast<u32>(nannpc_array_len * 195)},
    };
    for (s64 group = 0; group < 3; group++) {
        u32 k = groups[group].start;
        for (s32 i = 0; i < groups[group].count; i++, tobi++, k += nannpc_array_len) {
            wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[groups[group].first + i];
            npc->mode = 0;
            npc->userWork = tobi;
            tobi->m_Group = group;
            tobi->m_Wait = static_cast<s32>(*static_cast<f32*>(nannpc_array2.At(k)));
            tobi->m_Param[0] = *static_cast<f32*>(nannpc_array2.At(k + 1));
            tobi->m_Param[1] = *static_cast<f32*>(nannpc_array2.At(k + 2));
            tobi->m_Param[2] = *static_cast<f32*>(nannpc_array2.At(k + 3));
        }
    }
}

// The crowds land: the sailors and the minions stop flying and take a random step of their
// motions, the second crowd only stops.
// 0x7100a45aa0
static void tobikakaru_end() {
    for (s32 i = 10; i < 105; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = nullptr;
        SetRandomStep(npc, s_SuifuAnime1);
    }
    for (s32 i = 105; i < 205; i++) {
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
    }
    for (s32 i = 205; i < 305; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = nullptr;
        SetRandomStep(npc, s_Dai3AnimeAfford);
    }
}

// A sailor looking about: in mode 1 or 2 it takes a random step of that motion, then (mode 101)
// it turns round every 21 to 42 frames.
// 0x7100a45df0
static void suifu_update(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    case 0:
        break;
    case 1:
        SetRandomStep(npc, s_SuifuAnime1);
        break;
    case 2:
        SetRandomStep(npc, s_SuifuAnime2);
        break;
    default:
        npc->lag = npc->lag - pouch::g_PouchData->fieldTimeStep;
        if (npc->lag <= 0.0f) {
            npc->lag = math::Randf(21.0f) + 21.0f;
            f32 dir = 90.0f;
            if (npc->dir >= 0.0f) {
                dir = npc->dir > 180.0f ? 90.0f : 270.0f;
            }
            npc->dir = dir;
        }
        return;
    }
    npc->mode = 101;
    npc->lag = math::Randf(30.0f);
}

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
