// The script namespace `muj_20`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include <math.h>

#include "math/interp.h"
#include "math/random.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include <cstdlib>
#include <random>
#include "wld/fld/nannpc.h"

namespace muj_20 {

// The NPCs' behaviour.
void updateNpc(wld::fld::nannpc::NanNpc* npc);

// The body attack's counters: the NPCs that have leapt off (g_BodyAttackHits) of those the
// attack hit (g_BodyAttackCount); how far the leaving NPCs go.
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackHits;    // 0x710260ae88
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackCount;   // 0x710260ae8c
extern __attribute__((visibility("hidden"))) f32 g_LeaveDistance;     // 0x710260ae90

// The crowd's own generator, seeded by the script so the crowd stands the same each time
// (0x710260a4c0).
extern __attribute__((visibility("hidden"))) std::mt19937 g_Random;

// NanNpc::mode of the crowd: fading in after a lag, waiting (3), hit by the body attack (4),
// leaping off (5 to 7); leaving (200 to 203).
const s32 MODE_LAG = 0;
const s32 MODE_WAIT = 1;
const s32 MODE_FADE_IN = 2;
const s32 MODE_STAY = 3;
const s32 MODE_HIT = 4;
const s32 MODE_HIT_WAIT = 5;
const s32 MODE_LEAP = 6;
const s32 MODE_LEAP_END = 7;
const s32 MODE_LEAVE = 200;
const s32 MODE_LEAVE_TURN = 201;
const s32 MODE_LEAVE_RUN = 202;
const s32 MODE_LEAVE_END = 203;

}  // namespace muj_20

// The thousand Elmoses' crowd: the frames of their wait.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"エルモス", "N_WaitB1", 0.0f},  {"エルモス", "N_WaitB1", 1.0f},  {"エルモス", "N_WaitB1", 2.0f},
    {"エルモス", "N_WaitB1", 3.0f},  {"エルモス", "N_WaitB1", 4.0f},  {"エルモス", "N_WaitB1", 5.0f},
    {"エルモス", "N_WaitB1", 6.0f},  {"エルモス", "N_WaitB1", 7.0f},  {"エルモス", "N_WaitB1", 8.0f},
    {"エルモス", "N_WaitB1", 9.0f},  {"エルモス", "N_WaitB1", 10.0f}, {"エルモス", "N_WaitB1", 11.0f},
    {"エルモス", "N_WaitB1", 12.0f}, {"エルモス", "N_WaitB1", 13.0f}, {"エルモス", "N_WaitB1", 14.0f},
    {"エルモス", "N_WaitB1", 15.0f}, {"エルモス", "N_WaitB1", 16.0f}, {"エルモス", "N_WaitB1", 17.0f},
    {"エルモス", "N_WaitB1", 18.0f}, {"エルモス", "N_WaitB1", 19.0f}, {nullptr, nullptr, 0.0f},
};
// The motion of the wait: the entries in turn (0x7100efec20).
static const s16 s_WaitAnime[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, -1};

// The milliseconds since the NPC's timed move started.
static inline s32 GetElapsed(const wld::fld::nannpc::NanNpc* npc) {
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - npc->startTime)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

// The point the leaving NPCs run away from.
static const math::Vec3 s_LeaveCenter(0.0f, 0.0f, -10.0f);

// 0x7100a3c1a0
void muj_20::updateNpc(wld::fld::nannpc::NanNpc* npc) {
    // The NPC faces the middle.
    npc->dir = npc->pos.get_x() >= 0.0f ? 270.0f : 90.0f;
    s32 mode = npc->mode;
    if (mode >= MODE_LEAVE) {
        if (mode == MODE_LEAVE) {
            // A short step away from the middle.
            math::Vec3 away = npc->pos - s_LeaveCenter;
            away.set_y(0.0f);
            away.Normalize();
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_LEAVE_TURN;
            npc->subMode = 50;
            npc->moveStart = npc->pos;
            npc->moveEnd = npc->pos + away * g_LeaveDistance;
            mode = MODE_LEAVE_TURN;
        }
        s32 type;
        if (mode == MODE_LEAVE_TURN) {
            if (GetElapsed(npc) >= npc->subMode) {
                // Then the run off, 15 further.
                npc->pos = npc->moveEnd;
                npc->startTime = pouch::g_PouchData->fieldTime;
                npc->mode = MODE_LEAVE_RUN;
                npc->subMode = 6000;
                math::Vec3 away = npc->moveEnd - s_LeaveCenter;
                away.set_y(0.0f);
                away.Normalize();
                npc->moveStart = npc->moveEnd;
                npc->moveEnd = npc->moveStart + away * 15.0f;
            }
            type = 4;
        } else if (mode == MODE_LEAVE_RUN) {
            if (GetElapsed(npc) >= npc->subMode) {
                npc->mode = MODE_LEAVE_END;
            }
            type = 0;
        } else {
            return;
        }
        s32 time = static_cast<s32>(std::fmin(std::fmax(static_cast<f32>(GetElapsed(npc)), 0.0f),
                                              static_cast<f32>(npc->subMode)));
        f32 x = IntplValue(npc->moveStart.get_x(), npc->moveEnd.get_x(), type, time, npc->subMode, false);
        f32 y = IntplValue(npc->moveStart.get_y(), npc->moveEnd.get_y(), type, time, npc->subMode, false);
        f32 z = IntplValue(npc->moveStart.get_z(), npc->moveEnd.get_z(), type, time, npc->subMode, false);
        npc->pos = math::Vec3(x, y, z);
        return;
    }

    switch (mode) {
    case MODE_LAG:
        // A lag by the NPC's distance from the front, and some.
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->mode = MODE_WAIT;
        npc->subMode = npc->slot * 3 + std::uniform_int_distribution<s32>(0, 999)(g_Random);
        // fall through
    case MODE_WAIT:
        if (npc->subMode <= GetElapsed(npc)) {
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_FADE_IN;
            npc->subMode = 500;
        }
        // fall through
    case MODE_FADE_IN: {
        s32 elapsed = GetElapsed(npc);
        if (elapsed < npc->subMode) {
            f32 alpha = IntplValue(0.0f, 255.0f, 0, elapsed, npc->subMode, false);
            npc->paper->alpha = static_cast<f32>(static_cast<u32>(alpha)) / 255.0f;
            break;
        }
        npc->paper->alpha = 1.0f;
        npc->mode = MODE_STAY;
        break;
    }
    case MODE_STAY:
        break;
    case MODE_HIT: {
        // Hit: it waits the longer the nearer it is to where it leaps to (12.5 to 50).
        npc->moveEnd = npc->pos;
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->mode = MODE_HIT_WAIT;
        f32 dx = npc->moveStart.get_x() - npc->pos.get_x();
        f32 dz = npc->moveStart.get_z() - npc->pos.get_z();
        f32 dist = std::fmin(std::fmax(std::sqrt(dz * dz + dx * dx + 0.0f), 12.5f), 50.0f);
        f32 rate = (dist - 12.5f) / 37.5f;
        npc->subMode = static_cast<s32>(1000.0f - (rate * 1000.0f + (1.0f - rate) * 550.0f)) +
                       std::uniform_int_distribution<s32>(0, 14)(math::g_RandomEngine) * 20;
    }
        // fall through
    case MODE_HIT_WAIT: {
        if (GetElapsed(npc) < npc->subMode) {
            break;
        }
        npc->startTime = pouch::g_PouchData->fieldTime;
        f32 dx = npc->moveStart.get_x() - npc->moveEnd.get_x();
        f32 dz = npc->moveStart.get_z() - npc->moveEnd.get_z();
        f32 dist = std::fmin(std::fmax(std::sqrt(dz * dz + dx * dx + 0.0f), 12.5f), 50.0f);
        f32 rate = (dist - 12.5f) / 37.5f;
        npc->mode = MODE_LEAP;
        npc->subMode = static_cast<s32>(rate * 1000.0f + (1.0f - rate) * 250.0f);
        npc->jumpA = 500.0f;
        npc->lag = std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine);
    }
        // fall through
    case MODE_LEAP:
        if (GetElapsed(npc) >= npc->subMode) {
            // Landed where it leapt to: counted, then the leap back.
            g_BodyAttackHits++;
            npc->pos = npc->moveStart;
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_LEAP_END;
            // TODO: subMode from the distance (500 to 800), the direction and height of the leap
            // back (atan2 by table 0x7100d18094) and its arc along a math::bezier::EasingParam
            // curve (0x71002789a0), about 2 KB of main.
            break;
        }
        // TODO: the leap's arc along the bezier curve with the height jumpA and the turn lag.
        break;
    case MODE_LEAP_END:
        // TODO: the leap back to moveEnd along its curve, then MODE_STAY.
        break;
    }
}

// Places the crowd (500 NPCs): from the generator seeded with `initFixedSeed`, each at a random
// angle around the ship, at a random distance between the inner and the outer ring (farther
// behind), facing the middle, hidden until its lag is over.
// 0x7100a3d050
static void elmos1000tai_nannpc_mode_setup(u32 initFixedSeed) {
    muj_20::g_Random.seed(initFixedSeed);
    wld::fld::nannpc::Setup(s_Entries, nullptr, nullptr, nullptr, 500);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    for (s64 i = 0; i < 500; i++) {
        wld::fld::nannpc::Id id = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::AddNpc(id);
        wld::fld::nannpc::g_Work.table[i].update = nullptr;
        wld::fld::nannpc::Id anime = {wld::fld::nannpc::ID_INDEX, {i}};
        wld::fld::nannpc::SetAnimeTable(anime, s_WaitAnime, -1.0f);
    }
    wld::fld::nannpc::g_Work.flags |= 1;
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->paper->flags |= 4;
        npc->paper->alpha = 0.0f;
        npc->frameNum = i;
        npc->dir = 90.0f;
        f32 startX, startZ, endX, endZ, len, r;
        do {
            u32 angle = std::uniform_int_distribution<u32>(0, 359)(muj_20::g_Random);
            // The ring is farther out towards the back (180 degrees).
            s32 off = std::abs(180 - static_cast<s32>(angle));
            s32 outer = 630;
            if (off < 70) {
                outer = ((70 - off) * 1000) / 70 + 630;
            }
            f32 rad = static_cast<f32>(angle) * 6.2831855f / 360.0f;
            f32 s = std::sin(rad);
            f32 c = std::cos(rad);
            f32 k = c >= 0.0f ? 0.64f : 0.5f;
            startX = (s * 270.0f + 0.0f) * 0.1f;
            startZ = (c * k * 300.0f - 100.0f) * 0.1f;
            endX = (static_cast<f32>(outer) * 0.9f * s + 0.0f) * 0.1f;
            endZ = (c * k * static_cast<f32>(outer) - 100.0f) * 0.1f;
            f32 dx = startX - endX;
            f32 dz = startZ - endZ;
            len = std::sqrt(dz * dz + dx * dx + 0.0f);
            r = static_cast<f32>(std::uniform_int_distribution<u32>(0, 65)(muj_20::g_Random));
        } while (len < r);
        npc->pos.set_x(math::intplGetValue(0, startX, endX, r, len));
        npc->pos.set_z(math::intplGetValue(0, startZ, endZ, r, len));
        npc->pos.set_y(10.0f);
        npc->slot = static_cast<s32>(r / 0.1f + 300.0f);
    }
    muj_20::g_BodyAttackCount = 0;
    muj_20::g_BodyAttackHits = 0;
    as::Context::current()->done();
}

static void elmos1000tai_start() {
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->update = muj_20::updateNpc;
        npc->mode = 0;
    }
    muj_20::g_BodyAttackCount = 0;
    muj_20::g_BodyAttackHits = 0;
    as::Context::current()->done();
}

static void elmos1000tai_wait_start() {
    // FAKE: the guard keeps the table's load out of the size's block, so the two are addressed
    // separately as in main (see docs/FAKES.md)
    if (wld::fld::nannpc::g_Work.tableSize > 0) {
        wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
        for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
            if ((u32)table[i].mode < 2) {
                as::Context::running()->wait();
                return;
            }
        }
    }
    as::Context::current()->done();
}

// Elmos' body attack: from `hit_pos` along `hit_normal` (on the ground), the waiting NPCs in a
// cone ahead are knocked to leap off, the more of them the harder the hit (`hit_power`, 0 to 1).
// The reach is the farthest waiting NPC within 60 degrees, up to 50.
// 0x7100a3d9e0
static void elmos1000tai_body_attack(const math::Vec3& hit_pos, const math::Vec3& hit_normal, f32 hit_power) {
    const f32 PI = 3.14159265f;
    f32 wide = std::cos(PI / 180.0f * 60.0f);
    f32 narrow = std::cos(PI / 180.0f * 10.0f);
    math::Vec3 dir(hit_normal.get_x(), 0.0f, hit_normal.get_z());
    dir.Normalize();
    f32 power = std::fmin(std::fmax(hit_power, 0.0f), 1.0f);

    wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
    s32 num = wld::fld::nannpc::g_Work.tableSize;
    f32 reach = 2500.0f;
    s32 inCone = 0;
    if (num > 0) {
        f32 farthest = 0.0f;
        for (s32 i = 0; i < num; i++) {
            math::Vec3 to(table[i].pos.get_x() - hit_pos.get_x(), 0.0f, table[i].pos.get_z() - hit_pos.get_z());
            f32 dist2 = to.get_x() * to.get_x() + to.get_z() * to.get_z() + 0.0f;
            to.Normalize();
            f32 cosine = dir.get_x() * to.get_x() + dir.get_z() * to.get_z();
            if (cosine > wide && table[i].mode == muj_20::MODE_STAY && farthest < dist2) {
                farthest = dist2;
                if (dist2 >= 2500.0f) {
                    break;
                }
            }
        }
        if (farthest != 0.0f) {
            reach = farthest;
        }
        // The waiting NPCs in the narrow cone within the reach (nearer the edge of the cone, the
        // shorter).
        for (s32 i = 0; i < num; i++) {
            math::Vec3 to(table[i].pos.get_x() - hit_pos.get_x(), 0.0f, table[i].pos.get_z() - hit_pos.get_z());
            f32 dist2 = to.get_x() * to.get_x() + to.get_z() * to.get_z() + 0.0f;
            to.Normalize();
            f32 cosine = dir.get_x() * to.get_x() + dir.get_z() * to.get_z();
            f32 scale = cosine * 0.6f + 0.39999998f;
            if (cosine > narrow && table[i].mode == muj_20::MODE_STAY && dist2 <= scale * reach * scale) {
                inCone++;
            }
        }
    }
    // The share of them hit.
    s32 hitNum = static_cast<s32>(power * static_cast<f32>(inCone));
    s32 hit = 0;
    s32 seen = 0;
    for (s32 i = 0; i < num; i++) {
        wld::fld::nannpc::NanNpc* npc = &table[i];
        math::Vec3 to(npc->pos.get_x() - hit_pos.get_x(), 0.0f, npc->pos.get_z() - hit_pos.get_z());
        f32 dist2 = to.get_x() * to.get_x() + to.get_z() * to.get_z() + 0.0f;
        to.Normalize();
        f32 cosine = dir.get_x() * to.get_x() + dir.get_z() * to.get_z();
        f32 scale = cosine * 0.6f + 0.39999998f;
        if (cosine <= narrow || npc->mode != muj_20::MODE_STAY || dist2 > scale * reach * scale) {
            continue;
        }
        // Each one in the cone is hit with the chance still needed.
        f32 chance = std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine);
        if (static_cast<s32>(chance * static_cast<f32>(inCone - seen)) < hitNum - hit) {
            muj_20::g_BodyAttackCount++;
            npc->mode = muj_20::MODE_HIT;
            // A random point of the disc of radius 0.5.
            f32 rx, rz;
            do {
                rx = std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine) - 0.5f;
                rz = std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine) - 0.5f;
            } while (rx * rx + rz * rz + 0.0f > 0.25f);
            hit++;
            // TODO: the offset (rx, 0, rz) * 3 turned by the rotation from the z axis to `dir`
            // (a quaternion built with the constant 0x7100c372c0) and added to hit_pos gives
            // NanNpc::moveStart, where the NPC leaps to.
            npc->moveStart = hit_pos + math::Vec3(rx * 3.0f, 0.0f, rz * 3.0f);
        }
        seen++;
    }
    as::Context::current()->done();
}

static s32 elmos1000tai_get_body_attack_phase() {
    as::Context::current()->done();
    if (muj_20::g_BodyAttackCount == 0) {
        return 0;
    }
    return muj_20::g_BodyAttackHits != 0 ? 2 : 1;
}

static f32 elmos1000tai_get_body_attack_hit_rate() {
    as::Context::current()->done();
    as::Context::current()->done();
    if (muj_20::g_BodyAttackCount == 0 || muj_20::g_BodyAttackHits == 0) {
        return 0.0f;
    }
    f32 rate = (f32)muj_20::g_BodyAttackHits / (f32)muj_20::g_BodyAttackCount;
    return std::fmin(std::fmax(rate, 0.0f), 1.0f);
}

static void elmos1000tai_leave_start(f32 nDistance) {
    muj_20::g_LeaveDistance = nDistance;
    // FAKE: the count kept in a local and reread after the store gives main's reload order
    // (count, then table)
    s32 num = wld::fld::nannpc::g_Work.tableSize;
    for (s32 i = 0; i < num; i++) {
        if (wld::fld::nannpc::g_Work.table[i].mode == 3) {
            wld::fld::nannpc::g_Work.table[i].mode = 200;
            num = wld::fld::nannpc::g_Work.tableSize;
        }
    }
    as::Context::current()->done();
}

static bool elmos1000tai_is_all_leave() {
    as::Context::current()->done();
    s32 leaving = 0;
    // FAKE: the guard, as in elmos1000tai_wait_start
    if (wld::fld::nannpc::g_Work.tableSize > 0) {
        wld::fld::nannpc::NanNpc* table = wld::fld::nannpc::g_Work.table;
        for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
            if ((table[i].mode & ~3) == 200) {
                leaving++;
            }
        }
    }
    return leaving == wld::fld::nannpc::g_Work.tableSize;
}

const s32 Elmos1000TaiPhase_Stay = 0;  // 0x7100d4fd70
const s32 Elmos1000TaiPhase_Start = 1;  // 0x7100d4fd74
const s32 Elmos1000TaiPhase_Hit = 2;  // 0x7100d4fd78
const s32 Elmos1000TaiPhase_num = 3;  // 0x7100d4fd7c

// The script API of namespace `muj_20`.
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Stay("muj_20", "const as_s32 Elmos1000TaiPhase_Stay", &Elmos1000TaiPhase_Stay);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Start("muj_20", "const as_s32 Elmos1000TaiPhase_Start", &Elmos1000TaiPhase_Start);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_Hit("muj_20", "const as_s32 Elmos1000TaiPhase_Hit", &Elmos1000TaiPhase_Hit);
static as::RegisterGlobalProperty s_Elmos1000TaiPhase_num("muj_20", "const as_s32 Elmos1000TaiPhase_num", &Elmos1000TaiPhase_num);
static as::RegisterGlobalFunction s_elmos1000tai_nannpc_mode_setup("muj_20", asFUNCTION(elmos1000tai_nannpc_mode_setup), "void elmos1000tai_nannpc_mode_setup(u32 initFixedSeed)");
static as::RegisterGlobalFunction s_elmos1000tai_start("muj_20", asFUNCTION(elmos1000tai_start), "void elmos1000tai_start()");
static as::RegisterGlobalFunction s_elmos1000tai_wait_start("muj_20", asFUNCTION(elmos1000tai_wait_start), "void elmos1000tai_wait_start()");
static as::RegisterGlobalFunction s_elmos1000tai_body_attack("muj_20", asFUNCTION(elmos1000tai_body_attack), "void elmos1000tai_body_attack(const math::Vec3& hit_pos, const math::Vec3& hit_normal, f32 hit_power)");
static as::RegisterGlobalFunction s_elmos1000tai_get_body_attack_phase("muj_20", asFUNCTION(elmos1000tai_get_body_attack_phase), "s32 elmos1000tai_get_body_attack_phase()");
static as::RegisterGlobalFunction s_elmos1000tai_get_body_attack_hit_rate("muj_20", asFUNCTION(elmos1000tai_get_body_attack_hit_rate), "f32 elmos1000tai_get_body_attack_hit_rate()");
static as::RegisterGlobalFunction s_elmos1000tai_leave_start("muj_20", asFUNCTION(elmos1000tai_leave_start), "void elmos1000tai_leave_start(f32 nDistance)");
static as::RegisterGlobalFunction s_elmos1000tai_is_all_leave("muj_20", asFUNCTION(elmos1000tai_is_all_leave), "bool elmos1000tai_is_all_leave()");
