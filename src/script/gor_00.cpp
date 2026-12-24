// The script namespace `gor_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/angle.h"
#include "wld/btl/ac.h"
#include "wld/system.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/fld/party/active.h"
#include <algorithm>
#include <cmath>
#include <list>

namespace gor_00 {

/** The minions' behaviour while they run to their places. */
void updateGundanGatherNpc(wld::fld::nannpc::NanNpc* npc);

/** The behaviours of the charging minions and of the sailors walking away. */
void updateGundanNpc(wld::fld::nannpc::NanNpc* npc);
void updateSuifuAwayNpc(wld::fld::nannpc::NanNpc* npc);

}  // namespace gor_00

// NanNpc::mode while the minions run to their places (updateGundanGatherNpc).
static const s32 GUNDAN_GATHER_START = 0;
static const s32 GUNDAN_GATHER_WAIT = 1;
static const s32 GUNDAN_GATHER_GO = 2;
static const s32 GUNDAN_GATHER_RUN = 3;
static const s32 GUNDAN_GATHER_DONE = 4;

// NanNpc::mode while the minions charge (updateGundanNpc).
static const s32 GUNDAN_CHARGE_START = 0;
static const s32 GUNDAN_CHARGE_WAIT = 1;
static const s32 GUNDAN_CHARGE_JUMP_OUT = 10;   // picks a place near the middle of the circle to jump to
static const s32 GUNDAN_CHARGE_JUMP_BACK = 11;  // picks one further out
static const s32 GUNDAN_CHARGE_JUMP = 20;
static const s32 GUNDAN_CHARGE_STAND = 21;       // after the jump out
static const s32 GUNDAN_CHARGE_PACE_START = 22;  // after the jump back
static const s32 GUNDAN_CHARGE_PACE = 30;        // walks to and fro
static const s32 GUNDAN_CHARGE_RETURN_START = 100;
static const s32 GUNDAN_CHARGE_RETURN = 101;     // the charge is over: runs back to its place
static const s32 GUNDAN_CHARGE_STAY = 102;

// NanNpc::mode while the sailors walk away (updateSuifuAwayNpc): where they go next.
static const s32 SUIFU_AWAY_START = 0;         // to the left
static const s32 SUIFU_AWAY_CORNER = 1;
static const s32 SUIFU_AWAY_BACK = 10;
static const s32 SUIFU_AWAY_RIGHT = 20;
static const s32 SUIFU_AWAY_STAIRS_FOOT = 30;
static const s32 SUIFU_AWAY_STAIRS_TOP = 40;
static const s32 SUIFU_AWAY_MIDDLE = 50;
static const s32 SUIFU_AWAY_LEAVE = 60;
static const s32 SUIFU_AWAY_GONE = 99;
static const s32 SUIFU_AWAY_WALK_START = 100;  // begins the walk to the point picked
static const s32 SUIFU_AWAY_WALK = 101;

/** The crowd of minions and of sailors. */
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

/** Where the sailors stand; the minions' circle and the push area are placed from it too. */
static math::Vec3 s_SuifuBasePos(0.0f, -1.5f, -22.5f);

/** Waypoints for the sailors walking away. */
static math::Vec3 s_SuifuAwayPos0[4] = {
    math::Vec3(309.0f, 15.0f, -375.0f),
    math::Vec3(322.0f, 15.0f, -397.0f),
    math::Vec3(338.0f, 15.0f, -410.0f),
    math::Vec3(357.0f, 15.0f, -427.0f),
};
static math::Vec3 s_SuifuAwayPos1[4] = {
    math::Vec3(143.0f, 115.0f, -514.0f),
    math::Vec3(167.0f, 115.0f, -534.0f),
    math::Vec3(189.0f, 115.0f, -553.0f),
    math::Vec3(201.0f, 115.0f, -562.0f),
};

/** The motions of the minions running: two NPCs each. */
static s16 s_GundanRunAnime[] = {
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
    30,
    30,
    31,
    31,
    32,
    32,
    33,
    33,
    -1,
};

/** The motions of the minions waiting: four NPCs each. */
static s16 s_GundanWaitAnime[] = {
    0,
    0,
    0,
    0,
    1,
    1,
    1,
    1,
    2,
    2,
    2,
    2,
    3,
    3,
    3,
    3,
    4,
    4,
    4,
    4,
    5,
    5,
    5,
    5,
    6,
    6,
    6,
    6,
    7,
    7,
    7,
    7,
    8,
    8,
    8,
    8,
    9,
    9,
    9,
    9,
    10,
    10,
    10,
    10,
    11,
    11,
    11,
    11,
    12,
    12,
    12,
    12,
    13,
    13,
    13,
    13,
    14,
    14,
    14,
    14,
    15,
    15,
    15,
    15,
    16,
    16,
    16,
    16,
    17,
    17,
    17,
    17,
    18,
    18,
    18,
    18,
    19,
    19,
    19,
    19,
    -1,
};

/**
 * A minion's run to its place: one step along its direction, then, once its frames are over, its place and
 * the wait motions.
 */
// FAKE: a helper of its own, which gives its x and z the places on the stack that they have in the game.
static inline void RunGundanNpc(wld::fld::nannpc::NanNpc* npc) {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    f32 move = step * npc->speed;
    f32 dir = npc->moveDir;
    f32 x = npc->pos.get_x();
    f32 z = npc->pos.get_z();
    wld::MovePos(move, dir, &x, &z);
    npc->frame += step;
    npc->pos.set_z(z);
    npc->pos.set_x(x);
    if (static_cast<s32>(npc->frame) < npc->frameNum) {
        return;
    }
    npc->work[0] = 1;
    npc->pos = math::Vec3(npc->hpos.get_x(), npc->pos.get_y(), npc->hpos.get_z());
    wld::fld::nannpc::SetAnimeTable(npc, s_GundanWaitAnime, -1.0f);
    npc->mode++;
}

/**
 * The minions' behaviour while they run to their places (gundan1000tai_init installs it): a wait of 0 to 0.5
 * s more per sixth of the crowd, then a run to NanNpc::hpos at a random speed with the run motions, then the
 * wait motions.
 */
void gor_00::updateGundanGatherNpc(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    case GUNDAN_GATHER_START: {
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->subMode = (npc->slot % 6) * 500 + std::uniform_int_distribution<s32>(0, 499)(math::g_RandomEngine);
        npc->mode++;
    }
    case GUNDAN_GATHER_WAIT: {
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (npc->subMode < elapsed) {
            npc->mode++;
        }
        break;
    }
    case GUNDAN_GATHER_GO: {
        math::Vec3 pos = npc->pos;
        math::Vec3 d = npc->hpos - pos;
        f32 dist = std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());
        f32 dir = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), npc->hpos.get_x(), npc->hpos.get_z());
        s32 extra = std::uniform_int_distribution<s32>(0, 179)(math::g_RandomEngine);
        npc->frame = 0.0f;
        npc->work[0] = 0;
        f32 speed = (dist * 0.5f + (extra + 180) * 0.1f) * 0.5f / 60.0f;
        npc->speed = speed;
        npc->moveDir = dir;
        npc->frameNum = static_cast<s32>(dist / speed);
        wld::fld::nannpc::SetAnimeTable(npc, s_GundanRunAnime, -1.0f);
        npc->mode++;
    }
    case GUNDAN_GATHER_RUN: {
        RunGundanNpc(npc);
        break;
    }
    case GUNDAN_GATHER_DONE:
        npc->prevPos = npc->pos;
        break;
    }
}

/**
 * Pushes `a` and `b` apart when one stands on top of the other: of two closer than 2.5 across and 0.1 in
 * depth, the one with the smaller z moves 0.15 further along -z.
 */
static inline void PushApart(math::Vec3& a, math::Vec3& b) {
    if (std::fabs((a - b).get_x()) >= 2.5f || std::fabs(a.get_z() - b.get_z()) > 0.1f) {
        return;
    }
    if (a.get_z() > b.get_z()) {
        b.set_z(b.get_z() + -0.15f);
    } else {
        a.set_z(a.get_z() + -0.15f);
    }
}

/** Pushes `npc` apart from all the others. */
static inline void PushApartFromAll(wld::fld::nannpc::NanNpc* npc) {
    s32 slot = npc->slot;
    for (s32 j = 0; j < wld::fld::nannpc::g_Work.tableSize; j++) {
        if (slot == j) {
            continue;
        }
        PushApart(npc->pos, wld::fld::nannpc::g_Work.table[j].pos);
    }
}

/** The end (-1) of the motion ids at `table`, looked for in at most 256 of them. */
static inline const s16* FindAnimeEnd(const s16* table) {
    const s16* end = table;
    for (s32 i = 0; i < 256 && *end != -1; ++i, ++end) {
    }
    return end;
}

/**
 * The minions' behaviour during the charge (gundan1000tai_totsugeki installs it): each waits a random time,
 * jumps to a random place near the circle, then runs back to its own place when gundan1000tai_totsuend sets
 * work[1] (the GameCube release's gundan1000tai_seq01).
 */
void gor_00::updateGundanNpc(wld::fld::nannpc::NanNpc* npc) {
    // The position GUNDAN_CHARGE_RETURN works on.
    f32 x;
    f32 z;
    switch (npc->mode) {
    case GUNDAN_CHARGE_START: {
        npc->prevPos = npc->pos;
        npc->work[0] = 0;
        npc->work[1] = 0;
        s32 r = std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine);
        if (r < 50) {
            npc->mode = GUNDAN_CHARGE_JUMP_OUT;
        } else {
            npc->mode = GUNDAN_CHARGE_WAIT;
            if (r < 150) {
                npc->subMode = std::uniform_int_distribution<s32>(0, 499)(math::g_RandomEngine) + 300;
            } else {
                npc->subMode = std::uniform_int_distribution<s32>(0, 2499)(math::g_RandomEngine) + 500;
            }
            npc->startTime = pouch::g_PouchData->fieldTime;
        }
        break;
    }
    case GUNDAN_CHARGE_WAIT: {
        if (npc->work[1] != 0) {
            npc->mode = GUNDAN_CHARGE_RETURN_START;
            break;
        }
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (elapsed <= npc->subMode) {
            return;
        }
        wld::fld::nannpc::SetAnimeTable(npc, s_GundanRunAnime, -1.0f);
        npc->mode = GUNDAN_CHARGE_JUMP_OUT;
        break;
    }
    case GUNDAN_CHARGE_JUMP_OUT:
    case GUNDAN_CHARGE_JUMP_BACK: {
        s32 minR = npc->mode == GUNDAN_CHARGE_JUMP_OUT ? 25 : 120;
        npc->startTime = pouch::g_PouchData->fieldTime;
        s32 maxR = npc->mode == GUNDAN_CHARGE_JUMP_OUT ? 24 : 179;
        npc->hpos = npc->pos;
        f32 radius = static_cast<f32>(std::uniform_int_distribution<s32>(0, maxR)(math::g_RandomEngine) + minR) * 0.1f;
        f32 angle = static_cast<f32>(std::uniform_int_distribution<s32>(0, 359)(math::g_RandomEngine)) * 6.2831855f / 360.0f;
        f32 sin = nn::util::SinEst(angle);
        f32 cos = nn::util::CosEst(angle);
        npc->moveStart = s_SuifuBasePos;
        npc->moveStart.set_x(radius * sin * 0.9f + -3.0f + npc->moveStart.get_x());
        npc->moveStart.set_y(npc->moveStart.get_y() + 1.5f);
        npc->moveStart.set_z(npc->moveStart.get_z() + (radius * cos * 0.5f + -30.0f));
        f32 height = static_cast<f32>(std::uniform_int_distribution<s32>(0, 59)(math::g_RandomEngine) + 50) * 0.1f;
        f32 jumpA = height * -4.0f;
        npc->jumpA = jumpA;
        npc->jumpB = (npc->moveStart.get_y() - npc->hpos.get_y()) - jumpA;
        npc->subMode = std::uniform_int_distribution<s32>(0, 499)(math::g_RandomEngine) + 1200;
        if (npc->mode == GUNDAN_CHARGE_JUMP_OUT) {
            npc->frameNum = GUNDAN_CHARGE_STAND;  // the step after the jump
            if (npc->hpos.get_x() < npc->moveStart.get_x()) {
                npc->dir = 90.0f;
            } else {
                npc->dir = 270.0f;
            }
        } else {
            npc->frameNum = GUNDAN_CHARGE_PACE_START;
            if (npc->hpos.get_x() < npc->moveStart.get_x()) {
                npc->dir = 270.0f;
            } else {
                npc->dir = 90.0f;
            }
        }
        npc->mode = GUNDAN_CHARGE_JUMP;
        wld::fld::nannpc::SetAnimeTable(npc, s_GundanRunAnime, -1.0f);
        break;
    }
    case GUNDAN_CHARGE_JUMP: {
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (elapsed < npc->subMode) {
            f32 t = static_cast<f32>(elapsed) / static_cast<f32>(npc->subMode);
            npc->pos.set_x(IntplValue(npc->hpos.get_x(), npc->moveStart.get_x(), 0, elapsed, npc->subMode, false));
            npc->pos.set_z(IntplValue(npc->hpos.get_z(), npc->moveStart.get_z(), 0, elapsed, npc->subMode, false));
            npc->pos.set_y(t * (t * npc->jumpA + npc->jumpB) + npc->hpos.get_y());
        } else {
            npc->mode = npc->frameNum;
            npc->pos = npc->moveStart;
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->subMode = std::uniform_int_distribution<s32>(0, 1999)(math::g_RandomEngine) + 500;
        }
        break;
    }
    case GUNDAN_CHARGE_STAND: {
        if (npc->work[1] != 0) {
            npc->mode = GUNDAN_CHARGE_RETURN_START;
            break;
        }
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (elapsed <= npc->subMode) {
            return;
        }
        npc->mode = GUNDAN_CHARGE_JUMP_BACK;
        return;
    }
    case GUNDAN_CHARGE_PACE_START: {
        if (npc->work[1] != 0) {
            npc->mode = GUNDAN_CHARGE_STAY;
            break;
        }
        npc->subMode = std::uniform_int_distribution<s32>(0, 1999)(math::g_RandomEngine) + 500;
        f32 x = npc->pos.get_x();
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->prevPos = npc->pos;
        npc->jumpA = x + 1.5f;
        npc->jumpB = x + -1.5f;
        s32 dirFlag = std::uniform_int_distribution<s32>(0, 0)(math::g_RandomEngine);
        // The walk's speed is kept in NanNpc::frame.
        if (dirFlag != 0) {
            npc->frame = 0.1f;
            npc->dir = 90.0f;
        } else {
            npc->frame = -0.1f;
            npc->dir = 270.0f;
        }
        npc->mode = GUNDAN_CHARGE_PACE;
        return;
    }
    case GUNDAN_CHARGE_PACE: {
        if (npc->work[1] != 0) {
            npc->mode = GUNDAN_CHARGE_STAY;
            break;
        }
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (elapsed <= npc->subMode) {
            f32 right = npc->jumpA;
            f32 x = npc->pos.get_x();
            if (right < x) {
                npc->frame = -0.1f;
                npc->dir = 270.0f;
            }
            if (npc->jumpB > x) {
                npc->frame = 0.1f;
                npc->dir = 90.0f;
            }
            npc->pos.set_x(x + npc->frame * pouch::g_PouchData->fieldTimeStep);
            return;
        }
        npc->mode = GUNDAN_CHARGE_JUMP_OUT;
        break;
    }
    case GUNDAN_CHARGE_RETURN_START: {
        s32 r = std::uniform_int_distribution<s32>(0, 179)(math::g_RandomEngine);
        f32 radius = static_cast<f32>(r + 120) * 0.1f;
        s32 deg = std::uniform_int_distribution<s32>(0, 359)(math::g_RandomEngine);
        f32 angle = static_cast<f32>(deg) * 6.2831855f / 360.0f;
        f32 sin = nn::util::SinEst(angle);
        f32 cos = nn::util::CosEst(angle);
        npc->moveStart.set_x(radius * sin * 0.9f + 3.0f + s_SuifuBasePos.get_x());
        npc->moveStart.set_z(s_SuifuBasePos.get_z() + (radius * cos * 0.5f + -30.0f));
        math::Vec3 pos = npc->pos;
        math::Vec3 d = npc->hpos - pos;
        f32 dist = std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());
        f32 dir = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), npc->hpos.get_x(), npc->hpos.get_z());
        f32 extra = static_cast<f32>(std::uniform_int_distribution<s32>(0, 179)(math::g_RandomEngine) + 180);
        npc->frame = 0.0f;
        // FAKE: 0.1f comes from its bits, hidden from the optimiser, so that it is set before dist * 0.5f.
        u32 bits = 0x3dcccccd;
        FAKE_VALUE(bits);
        f32 unit = __builtin_bit_cast(f32, bits);
        f32 speed = (dist * 0.5f + extra * unit) / 60.0f;
        npc->speed = speed;
        npc->moveDir = dir;
        npc->frameNum = static_cast<s32>(dist / speed);
        npc->mode = GUNDAN_CHARGE_RETURN;
    }
    case GUNDAN_CHARGE_RETURN: {
        f32 step = wld::btl::ac::GetFrameStep();
        f32 move = step * npc->speed;
        f32 dir = npc->moveDir;
        x = npc->pos.get_x();
        z = npc->pos.get_z();
        wld::MovePos(move, dir, &x, &z);
        npc->frame += step;
        npc->pos.set_z(z);
        npc->pos.set_x(x);
        if (static_cast<s32>(npc->frame) < npc->frameNum) {
            break;
        }
        npc->mode = GUNDAN_CHARGE_STAY;
        npc->pos = math::Vec3(npc->hpos.get_x(), npc->pos.get_y(), npc->hpos.get_z());
        PushApartFromAll(npc);
        break;
    }
    case GUNDAN_CHARGE_STAY:
        if (npc->work[0] == 0) {
            PushApartFromAll(npc);
        }
        if (FindAnimeEnd(npc->animeTable) != FindAnimeEnd(s_GundanWaitAnime)) {
            wld::fld::nannpc::SetAnimeTable(npc, s_GundanWaitAnime, -1.0f);
        }
        npc->work[0] = 1;
        break;
    }
}

/** The motions of the sailors walking away. */
static s16 s_SuifuAwayRunAnime[] = {
    20,
    21,
    22,
    23,
    24,
    25,
    26,
    27,
    28,
    29,
    30,
    31,
    32,
    33,
    34,
    35,
    36,
    37,
    38,
    39,
    -1,
};
static s16 s_SuifuAwayWaitAnime[] = {
    40,
    41,
    42,
    43,
    44,
    45,
    46,
    47,
    48,
    49,
    50,
    51,
    52,
    53,
    54,
    55,
    56,
    57,
    58,
    59,
    -1,
};

/**
 * The sailors' behaviour as they walk away (suifu100taikikan_away installs it): a chain of walks to the next
 * point (SUIFU_AWAY_WALK goes to NanNpc::hpos, then on to the step kept in NanNpc::frameNum), to the back of
 * the plaza, up the stairs, then out of sight (the GameCube release's suifu100taikikan_seq01).
 */
void gor_00::updateSuifuAwayNpc(wld::fld::nannpc::NanNpc* npc) {
    math::Vec3 delta;
    switch (npc->mode) {
    case SUIFU_AWAY_START:
        npc->hpos = npc->pos;
        npc->hpos.set_x((static_cast<f32>(math::Randi(0, 49)) + -180.0f) * 0.1f + s_SuifuBasePos.get_x());
        npc->speed = (static_cast<f32>(math::Randi(0, 119)) + 140.0f) * 0.1f;
        npc->dir = 270.0f;
        wld::fld::nannpc::SetAnimeTable(npc, s_SuifuAwayRunAnime, -1.0f);
        npc->frameNum = SUIFU_AWAY_CORNER;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    case SUIFU_AWAY_CORNER:
        npc->hpos = npc->pos;
        npc->hpos.set_x((static_cast<f32>(math::Randi(0, 29)) + -255.0f) * 0.1f + s_SuifuBasePos.get_x());
        npc->hpos.set_z((static_cast<f32>(math::Randi(0, 29)) + -230.0f) * 0.1f + s_SuifuBasePos.get_z());
        npc->dir = 270.0f;
        wld::fld::nannpc::SetAnimeTable(npc, s_SuifuAwayWaitAnime, -1.0f);
        npc->frameNum = SUIFU_AWAY_BACK;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    case SUIFU_AWAY_BACK:
        npc->hpos = npc->pos;
        npc->hpos.set_z((static_cast<f32>(math::Randi(0, 49)) + -350.0f) * 0.1f + s_SuifuBasePos.get_z());
        npc->frameNum = SUIFU_AWAY_RIGHT;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    case SUIFU_AWAY_RIGHT: {
        npc->hpos = npc->pos;
        f32 dx = (static_cast<f32>(math::Randi(0, 49)) + 520.0f) * 0.1f;
        f32 x = dx + s_SuifuBasePos.get_x();
        npc->hpos.set_x(npc->hpos.get_x() + x);
        npc->dir = 90.0f;
        wld::fld::nannpc::SetAnimeTable(npc, s_SuifuAwayRunAnime, -1.0f);
        npc->frameNum = SUIFU_AWAY_STAIRS_FOOT;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    }
    case SUIFU_AWAY_STAIRS_FOOT: {
        s32 idx = math::Randi(0, 2);
        npc->hpos = s_SuifuAwayPos0[idx] * 0.1f + s_SuifuBasePos;
        npc->dir = 90.0f;
        wld::fld::nannpc::SetAnimeTable(npc, s_SuifuAwayWaitAnime, -1.0f);
        npc->frameNum = SUIFU_AWAY_STAIRS_TOP;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    }
    case SUIFU_AWAY_STAIRS_TOP: {
        s32 idx = math::Randi(0, 2);
        npc->hpos = s_SuifuAwayPos1[idx] * 0.1f + s_SuifuBasePos;
        npc->dir = 270.0f;
        npc->frameNum = SUIFU_AWAY_MIDDLE;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    }
    case SUIFU_AWAY_MIDDLE:
        npc->hpos = npc->pos;
        npc->hpos.set_x((static_cast<f32>(math::Randi(0, 59)) + -30.0f) * 0.1f + s_SuifuBasePos.get_x());
        npc->dir = 270.0f;
        npc->frameNum = SUIFU_AWAY_LEAVE;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    case SUIFU_AWAY_LEAVE: {
        f32 z = s_SuifuBasePos.get_z() + -10.0f;
        math::Vec3 pos = npc->pos;
        pos.set_z(pos.get_z() + z);
        npc->hpos = pos;
        npc->dir = 270.0f;
        npc->frameNum = SUIFU_AWAY_GONE;
        npc->mode = SUIFU_AWAY_WALK_START;
        break;
    }
    case SUIFU_AWAY_GONE:
        npc->pos.Set(0.0f, -1000.0f, 0.0f);
        break;
    case SUIFU_AWAY_WALK_START:
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->prevPos = npc->pos;
        npc->mode = SUIFU_AWAY_WALK;
    case SUIFU_AWAY_WALK: {
        delta = npc->hpos - npc->prevPos;
        f32 dist = math::Vec3Static::Distance(math::Vec3::Zero(), delta);
        f32 duration = dist * 1000.0f / npc->speed;
        // Truncated to whole frames.
        s32 dur = static_cast<s32>(std::trunc(duration));
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (elapsed < dur) {
            f32 t = static_cast<f32>(elapsed) / static_cast<f32>(static_cast<s32>(duration));
            math::Vec3 step;
            step = delta * t;
            npc->pos = npc->prevPos + step;
        } else {
            npc->pos = npc->hpos;
            npc->mode = npc->frameNum;
        }
        break;
    }
    }
}

/** A random point on the minions' circle around the base position (the source of their sounds). */
static void gundan1000tai_circle_pos_func(math::Vec3& pos) {
    f32 radius = static_cast<f32>(math::Randi(0, 179) + 120) * 0.1f;
    f32 angle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
    f32 sin = nn::util::SinEst(angle);
    f32 cos = nn::util::CosEst(angle);
    pos.Set(0.9f * (radius * sin) + 0.0f + s_SuifuBasePos.get_x(), s_SuifuBasePos.get_y() + 1.5f,
            (0.5f * (radius * cos) + -30.0f) + s_SuifuBasePos.get_z());
    as::Context::current()->done();
}

/** Sets up the 400 minions of the army on the plaza. */
static void gundan1000tai_nannpc_init() {
    wld::fld::nannpc::Setup(s_GundanEntries, nullptr, nullptr, nullptr, 400);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    as::Context::current()->done();
}

/** Places the 400 minions. */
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

/**
 * Gives every minion a random place on the circle around the base position (NanNpc::hpos) and a start beside
 * the screen, on the left for a place left of the middle and on the right otherwise, and starts their run
 * (updateGundanGatherNpc). Places on top of each other are then pushed apart as gundan1000tai_hosei does.
 */
static void gundan1000tai_init() {
    for (s64 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        f32 radius = static_cast<f32>(math::Randi(0, 179) + 120) * 0.1f;
        f32 angle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
        f32 sin = math::SinRad(angle);
        f32 cos = math::CosRad(angle);
        math::Vec3 hpos(0.9f * (radius * sin) + 0.0f + s_SuifuBasePos.get_x(), s_SuifuBasePos.get_y() + 1.5f,
                        (0.5f * (radius * cos) + -30.0f) + s_SuifuBasePos.get_z());
        npc->hpos = hpos;
        bool left = hpos.get_x() < s_SuifuBasePos.get_x() + 3.0f;
        f32 startX = s_SuifuBasePos.get_x() + (left ? -28.0f : 34.0f);
        npc->dir = left ? 90.0f : 270.0f;
        f32 startRadius = static_cast<f32>(math::Randi(0, 99)) * 0.1f;
        f32 startAngle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
        f32 startSin = math::SinRad(startAngle);
        f32 startCos = math::CosRad(startAngle);
        npc->pos.Set(startX + startRadius * startSin + s_SuifuBasePos.get_x(), s_SuifuBasePos.get_y() + 1.5f,
                     (startRadius * startCos + -30.0f) + s_SuifuBasePos.get_z());
        npc->update = gor_00::updateGundanGatherNpc;
        npc->mode = GUNDAN_GATHER_START;
        npc->slot = static_cast<s32>(i);
    }
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        for (s32 j = 0; j < wld::fld::nannpc::g_Work.tableSize; j++) {
            if (j == i) {
                continue;
            }
            math::Vec3& a = npc->hpos;
            math::Vec3& b = wld::fld::nannpc::g_Work.table[j].hpos;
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

/** Lets the army charge. */
static void gundan1000tai_totsugeki() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = gor_00::updateGundanNpc;
        npc->mode = GUNDAN_CHARGE_START;
    }
    as::Context::current()->done();
}

/**
 * How far the minions' charge pushes a character at `pos` along x this frame: more the nearer it stands to
 * the left and to the front of the push area, nothing above it.
 */
static inline f32 AreaPush(const math::Vec3& pos) {
    f32 baseX = s_SuifuBasePos.get_x();
    if (pos.get_y() > s_SuifuBasePos.get_y() + 7.0f) {
        return 0.0f;
    }
    f32 x = pos.get_x();
    f32 z = pos.get_z();
    s32 area;
    if (z <= -48.0f) {
        area = x < baseX + 6.0f ? 20 : x < baseX + 8.0f ? 17
                                   : x < baseX + 10.0f  ? 13
                                   : x < baseX + 12.0f  ? 9
                                   : x < baseX + 14.0f  ? 4
                                                        : x < baseX + 16.0f;
    } else if (z <= -43.0f) {
        area = x < baseX + 6.0f ? 16 : x < baseX + 8.0f ? 12
                                   : x < baseX + 10.0f  ? 8
                                   : x < baseX + 12.0f  ? 4
                                                        : x < baseX + 14.0f;
    } else if (z <= -36.0f) {
        area = x < baseX + 6.0f ? 16 : x < baseX + 8.0f ? 4
                                   : x < baseX + 10.0f  ? 2
                                                        : x < baseX + 12.0f;
    } else {
        area = 0;
    }
    return static_cast<f32>(area) * 0.1f;
}

/** How far the minions' charge pushes Mario and the partner this frame. */
static void gundan1000tai_areacheck(f32& mario_x, f32& party_x) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::party::GetFirstActiveParty();
    mario_x = AreaPush(mario->m_Position) * pouch::g_PouchData->fieldTimeStep;
    f32 push = 0.0f;
    if (party != nullptr) {
        push = AreaPush(party->m_Position) * pouch::g_PouchData->fieldTimeStep;
    }
    party_x = push;
    as::Context::current()->done();
}

/** Ends the charge: the minions go back to their places. */
static void gundan1000tai_totsuend() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::g_Work.table[i].work[1] = 1;
    }
    as::Context::current()->done();
}

/**
 * Pushes apart the minions that stand on top of each other: of two closer than 2.5 across and 0.1 in depth,
 * the one with the smaller z moves 0.15 further along -z.
 */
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

/** The motions of the sailors waiting: two NPCs each. */
static const s16 s_SuifuWaitAnime[] = {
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

/** The sailors' behaviour while they wait. */
static void updateSuifuWaitNpc(wld::fld::nannpc::NanNpc* npc) {
    npc->mode = 0;
}

/** Places the 100 sailors at random behind the base position. */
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

/** Lets the sailors walk away. */
static void suifu100taikikan_away() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->dir = 90.0f;
        npc->update = gor_00::updateSuifuAwayNpc;
        npc->mode = SUIFU_AWAY_START;
    }
    as::Context::current()->done();
}

/** The script API of namespace `gor_00`. */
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
