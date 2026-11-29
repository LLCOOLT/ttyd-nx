// The script namespace `gor_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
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
#include "wld/system.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include <cmath>
#include <list>

#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_00 {

// The minions' behaviour while they run to their places (0x71006717d0).
void updateGundanGatherNpc(wld::fld::nannpc::NanNpc* npc);

// The behaviours of the charging minions and of the sailors walking away.
void updateGundanNpc(wld::fld::nannpc::NanNpc* npc);
void updateSuifuAwayNpc(wld::fld::nannpc::NanNpc* npc);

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

// Where the sailors stand (0x71025ad860); the minions' circle and the push area are placed from
// it too.
static math::Vec3 s_SuifuBasePos(0.0f, -1.5f, -22.5f);

// The motions of the minions running (0x7100edb090): two NPCs each.
static const s16 s_GundanRunAnime[] = {
    20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27,
    28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, -1,
};

// The motions of the minions waiting (0x7100edb0ca): four NPCs each.
static const s16 s_GundanWaitAnime[] = {
    0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
    4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7,
    8, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 11, 11, 11, 11,
    12, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15,
    16, 16, 16, 16, 17, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19,
    -1,
};

// The minions' behaviour while they run to their places (gundan1000tai_init installs it): a
// wait of 0 to 0.5 s more per sixth of the crowd, then a run to NanNpc::hpos at a random speed
// with the run motions, then the wait motions.
// 0x71006717d0
void gor_00::updateGundanGatherNpc(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    case 0: {
        s32 slot = npc->slot;
        npc->startTime = pouch::g_PouchData->fieldTime;
        s32 lag = math::Randi(0, 499);
        npc->mode++;
        npc->subMode = lag + (slot % 6) * 500;
    }
    case 1: {
        nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
        s32 elapsed = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
        if (npc->subMode < elapsed) {
            npc->mode++;
        }
        break;
    }
    case 2: {
        f32 dist = math::Vec3Static::XZ_Distance(npc->pos, npc->hpos);
        f32 dir = wld::AngleABf(npc->pos.get_x(), npc->pos.get_z(), npc->hpos.get_x(), npc->hpos.get_z());
        s32 extra = math::Randi(0, 179);
        npc->frame = 0.0f;
        npc->work[0] = 0;
        f32 speed = (dist * 0.5f + (extra + 180) * 0.1f) * 0.5f / 60.0f;
        npc->speed = speed;
        npc->moveDir = dir;
        npc->frameNum = static_cast<s32>(dist / speed);
        wld::fld::nannpc::SetAnimeTable(npc, s_GundanRunAnime, -1.0f);
        npc->mode++;
    }
    case 3: {
        f32 x = npc->pos.get_x();
        f32 z = npc->pos.get_z();
        f32 step = pouch::g_PouchData->fieldTimeStep;
        wld::MovePos(step * npc->speed, npc->moveDir, &x, &z);
        npc->frame += step;
        npc->pos.set_z(z);
        npc->pos.set_x(x);
        if (static_cast<s32>(npc->frame) < npc->frameNum) {
            break;
        }
        npc->work[0] = 1;
        npc->pos.set_z(npc->hpos.get_z());
        npc->pos.set_x(npc->hpos.get_x());
        wld::fld::nannpc::SetAnimeTable(npc, s_GundanWaitAnime, -1.0f);
        npc->mode++;
        break;
    }
    case 4:
        npc->prevPos = npc->pos;
        break;
    }
}

// The minions' behaviour during the charge (gundan1000tai_totsugeki installs it): each waits a
// random time, jumps to a random place near the circle, then runs back to its own place when
// gundan1000tai_totsuend sets work[1] (the GameCube release's gundan1000tai_seq01).
// 0x7100671d90
void gor_00::updateGundanNpc(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    case 0: {
        npc->prevPos = npc->pos;
        npc->work[0] = 0;
        npc->work[1] = 0;
        s32 r = math::Randi(0, 999);
        if (r < 50) {
            npc->mode = 10;
        } else {
            npc->mode = 1;
            npc->subMode = r < 150 ? math::Randi(0, 499) + 300 : math::Randi(0, 2499) + 500;
            npc->startTime = pouch::g_PouchData->fieldTime;
        }
        break;
    }
    default:
        // TODO (4184 bytes): the wait (1), the jump set-up (10, 11), the jump (20), the waits at
        // the landing (21, 22) and the run back on the recall (100 onward), as in the GameCube
        // release's gundan1000tai_seq01 with the positions taken from s_SuifuBasePos.
        break;
    }
}

// The sailors' behaviour as they walk away (suifu100taikikan_away installs it): a chain of
// walks to the next point (state 100 walks to NanNpc::hpos, then goes to the next state), down
// and up the stairs, then out of sight (the GameCube release's suifu100taikikan_seq01).
// 0x7100672e00
void gor_00::updateSuifuAwayNpc(wld::fld::nannpc::NanNpc* npc) {
    switch (npc->mode) {
    default:
        // TODO (2428 bytes): the walk points (0 to 60), the hiding (99) and the timed walk (100,
        // 101), as in the GameCube release's suifu100taikikan_seq01.
        break;
    }
}

// A random point on the minions' circle around the base position (the source of their
// sounds).
// 0x7100673780
static void gundan1000tai_circle_pos_func(math::Vec3& pos) {
    f32 radius = static_cast<f32>(math::Randi(0, 179) + 120) * 0.1f;
    f32 angle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
    f32 sin = nn::util::SinEst(angle);
    f32 cos = nn::util::CosEst(angle);
    pos.Set(0.9f * (radius * sin) + 0.0f + s_SuifuBasePos.get_x(), s_SuifuBasePos.get_y() + 1.5f,
            s_SuifuBasePos.get_z() + (0.5f * (radius * cos) + -30.0f));
    as::Context::current()->done();
}

static void gundan1000tai_nannpc_init() {
    wld::fld::nannpc::Setup(s_GundanEntries, nullptr, nullptr, nullptr, 400);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    as::Context::current()->done();
}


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

// Gives every minion a random place on the circle around the base position (NanNpc::hpos) and
// a start beside the screen, on the left for a place left of the middle and on the right
// otherwise, and starts their run (updateGundanGatherNpc). Places on top of each other are then
// pushed apart as gundan1000tai_hosei does.
// 0x7100673ca0
static void gundan1000tai_init() {
    wld::fld::nannpc::Work& work = wld::fld::nannpc::g_Work;
    for (s64 i = 0; i < work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &work.table[i];
        f32 radius = static_cast<f32>(math::Randi(0, 179) + 120) * 0.1f;
        f32 angle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
        f32 destX = 0.9f * (radius * nn::util::SinEst(angle)) + 0.0f + s_SuifuBasePos.get_x();
        bool right = destX >= s_SuifuBasePos.get_x() + 3.0f;
        f32 startX = s_SuifuBasePos.get_x() + (right ? 34.0f : -28.0f);
        npc->hpos.Set(destX, s_SuifuBasePos.get_y() + 1.5f,
                      s_SuifuBasePos.get_z() + (0.5f * (radius * nn::util::CosEst(angle)) + -30.0f));
        npc->dir = right ? 270.0f : 90.0f;
        f32 startRadius = static_cast<f32>(math::Randi(0, 99)) * 0.1f;
        f32 startAngle = static_cast<f32>(math::Randi(0, 359)) * 6.2831855f / 360.0f;
        npc->update = gor_00::updateGundanGatherNpc;
        npc->mode = 0;
        npc->slot = static_cast<s32>(i);
        npc->pos.Set(startX + startRadius * nn::util::SinEst(startAngle) + s_SuifuBasePos.get_x(),
                     s_SuifuBasePos.get_y() + 1.5f,
                     s_SuifuBasePos.get_z() + startRadius * nn::util::CosEst(startAngle) + -30.0f);
    }
    for (s64 i = 0; i < work.tableSize; i++) {
        math::Vec3& a = work.table[i].hpos;
        for (s64 j = 0; j < work.tableSize; j++) {
            if (j == i) {
                continue;
            }
            math::Vec3& b = work.table[j].hpos;
            if (std::fabs(a.get_x() - b.get_x()) >= 2.5f || std::fabs(a.get_z() - b.get_z()) > 0.1f) {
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

static void gundan1000tai_totsugeki() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = gor_00::updateGundanNpc;
        npc->mode = 0;
    }
    as::Context::current()->done();
}

// How far the minions' charge pushes a character at `pos` along x this frame: more the nearer
// it stands to the left and to the front of the push area, nothing above it.
static f32 AreaPush(const math::Vec3& pos) {
    f32 baseX = s_SuifuBasePos.get_x();
    if (pos.get_y() > s_SuifuBasePos.get_y() + 7.0f) {
        return 0.0f;
    }
    f32 x = pos.get_x();
    f32 z = pos.get_z();
    s32 area;
    if (z <= -48.0f) {
        area = x < baseX + 6.0f ? 20 : x < baseX + 8.0f ? 17 : x < baseX + 10.0f ? 13
             : x < baseX + 12.0f ? 9 : x < baseX + 14.0f ? 4 : x < baseX + 16.0f;
    } else if (z <= -43.0f) {
        area = x < baseX + 6.0f ? 16 : x < baseX + 8.0f ? 12 : x < baseX + 10.0f ? 8
             : x < baseX + 12.0f ? 4 : x < baseX + 14.0f;
    } else if (z <= -36.0f) {
        area = x < baseX + 6.0f ? 16 : x < baseX + 8.0f ? 4 : x < baseX + 10.0f ? 2 : x < baseX + 12.0f;
    } else {
        area = 0;
    }
    return static_cast<f32>(area) * 0.1f;
}

// How far the minions' charge pushes Mario and the partner this frame.
// 0x7100674430
static void gundan1000tai_areacheck(f32& mario_x, f32& party_x) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    std::list<wld::fld::party::Party*> list = wld::fld::g_Manager->m_PartyManager->getActivePartyList();
    wld::fld::party::Party* party = list.empty() ? nullptr : list.front();
    mario_x = AreaPush(mario->m_Position) * pouch::g_PouchData->fieldTimeStep;
    f32 push = 0.0f;
    if (party != nullptr) {
        push = AreaPush(party->m_Position) * pouch::g_PouchData->fieldTimeStep;
    }
    party_x = push;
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
