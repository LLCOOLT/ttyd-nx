// The script namespace `muj_20`.

// FAKE: SetAnimeTable's `Id` is noescape here, as link-time optimisation infers it in main for this
// unit: elmos1000tai_nannpc_mode_setup's closing done() stays a tail call (docs/FAKES.md).
#define WLD_FLD_NANNPC_ANIME_ID_NOESCAPE
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include <math.h>

#include "math/angle.h"
#include "math/bezier.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/quat.h"
#include "math/random.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include <cstdlib>
#include <random>
#include "wld/fld/nannpc.h"

// FAKE: libc++ 13's uniform_int_distribution for u32, as the class template but without the
// overlay's noinline on the two-argument operator() (docs/FAKES.md): main inlines the crowd's u32
// draws (only this unit uses them); the overlay keeps the int draws out of line.
template <>
class std::uniform_int_distribution<u32> {
public:
    typedef u32 result_type;

    class param_type {
        result_type __a_;
        result_type __b_;

    public:
        typedef uniform_int_distribution distribution_type;

        explicit param_type(result_type __a = 0, result_type __b = std::numeric_limits<result_type>::max())
            : __a_(__a), __b_(__b) {}

        result_type a() const { return __a_; }
        result_type b() const { return __b_; }
    };

private:
    param_type __p_;

public:
    explicit uniform_int_distribution(result_type __a, result_type __b = std::numeric_limits<result_type>::max())
        : __p_(param_type(__a, __b)) {}

    template <class _URNG>
    result_type operator()(_URNG& __g) {
        return (*this)(__g, __p_);
    }
    template <class _URNG>
    result_type operator()(_URNG& __g, const param_type& __p);
};

template <class _URNG>
u32 std::uniform_int_distribution<u32>::operator()(_URNG& __g, const param_type& __p) {
    typedef u32 _UIntType;
    const _UIntType _Rp = _UIntType(__p.b()) - _UIntType(__p.a()) + _UIntType(1);
    if (_Rp == 1)
        return __p.a();
    const size_t _Dt = std::numeric_limits<_UIntType>::digits;
    typedef std::__independent_bits_engine<_URNG, _UIntType> _Eng;
    if (_Rp == 0)
        return static_cast<result_type>(_Eng(__g, _Dt)());
    size_t __w = _Dt - std::__libcpp_clz(_Rp) - 1;
    if ((_Rp & (std::numeric_limits<_UIntType>::max() >> (_Dt - __w))) != 0)
        ++__w;
    _Eng __e(__g, __w);
    _UIntType __u;
    do {
        __u = __e();
    } while (__u >= _Rp);
    return static_cast<result_type>(__u + __p.a());
}

namespace muj_20 {

// The NPCs' behaviour.
void updateNpc(wld::fld::nannpc::NanNpc* npc);

// The body attack's counters: the NPCs that have leapt off (g_BodyAttackHits) of those the
// attack hit (g_BodyAttackCount); how far the leaving NPCs go.
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackHits;    // 0x710260ae88
extern __attribute__((visibility("hidden"))) s32 g_BodyAttackCount;   // 0x710260ae8c
extern __attribute__((visibility("hidden"))) f32 g_LeaveDistance;     // 0x710260ae90

// A vector the unit zeroes at start-up (0x710260a4b0) that no code of the game reads.
__attribute__((visibility("hidden"))) math::Vec3 g_UnreadVec;

// The crowd's own generator, seeded by the script so the crowd stands the same each time
// (0x710260a4c0).
__attribute__((visibility("hidden"))) std::mt19937 g_Random(1);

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

// The point the leaving NPCs run away from, as the offset added to a position (built where it is
// used: main's static initialiser stores no global vector for it).
static inline math::Vec3 LeaveOffset() {
    return math::Vec3(0.0f, 0.0f, 10.0f);
}

// The ms the leap's hop takes to rise and fall again.
const f32 HOP_PERIOD = 500.0f;

// The NPC's position on its way from moveStart to moveEnd after `elapsed` ms of its subMode, by the
// easing `type`.
static inline math::Vec3 LeavePos(const wld::fld::nannpc::NanNpc* npc, s32 type, s32 elapsed) {
    s32 time = static_cast<s32>(std::fmin(std::fmax(static_cast<f32>(elapsed), 0.0f), static_cast<f32>(npc->subMode)));
    f32 x = IntplValue(npc->moveStart.get_x(), npc->moveEnd.get_x(), type, time, npc->subMode, false);
    f32 y = IntplValue(npc->moveStart.get_y(), npc->moveEnd.get_y(), type, time, npc->subMode, false);
    f32 z = IntplValue(npc->moveStart.get_z(), npc->moveEnd.get_z(), type, time, npc->subMode, false);
    return math::Vec3(x, y, z);
}

// The horizontal distance of two points, between 12.5 and 50.
static inline f32 LeapDistance(const math::Vec3& a, const math::Vec3& b) {
    f32 dx = a.get_x() - b.get_x();
    f32 dz = a.get_z() - b.get_z();
    return std::fmin(std::fmax(math::Vec3(dx, 0.0f, dz).Length(), 12.5f), 50.0f);
}

// 0x7100a3c1a0
void muj_20::updateNpc(wld::fld::nannpc::NanNpc* npc) {
    // The NPC faces the middle.
    npc->dir = npc->pos.get_x() < 0.0f ? 90.0f : 270.0f;
    s32 mode = npc->mode;
    switch (mode) {
    case MODE_LAG:
        // A lag by the NPC's distance from the front, and some.
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->subMode = std::uniform_int_distribution<s32>(0, 999)(g_Random) + npc->slot * 3;
        npc->mode = MODE_WAIT;
        // fall through
    case MODE_WAIT:
        if (GetElapsed(npc) >= npc->subMode) {
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_FADE_IN;
            npc->subMode = 500;
        }
        break;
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
        f32 dist = LeapDistance(npc->moveStart, npc->pos);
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
        f32 dist = LeapDistance(npc->moveStart, npc->moveEnd);
        f32 rate = (dist - 12.5f) / 37.5f;
        npc->mode = MODE_LEAP;
        npc->subMode = static_cast<s32>(rate * 1000.0f + (1.0f - rate) * 250.0f);
        npc->jumpA = HOP_PERIOD;
        npc->lag = std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine);
    }
        // fall through
    case MODE_LEAP: {
        s32 elapsed = GetElapsed(npc);
        s32 total = npc->subMode;
        if (total - elapsed <= 0) {
            // Landed where it leapt to: counted, then the leap back along an arc whose top is
            // between the two ends, as high above them as the hop is long.
            g_BodyAttackHits++;
            npc->pos = npc->moveStart;
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_LEAP_END;
            f32 dist = LeapDistance(npc->moveStart, npc->moveEnd);
            f32 rate = (dist - 12.5f) / 37.5f;
            npc->subMode = static_cast<s32>(rate * 500.0f + (1.0f - rate) * 800.0f);
            f32 top = dist * 15.0f / 50.0f +
                      (std::uniform_real_distribution<f32>(0.0f, 1.0f)(math::g_RandomEngine) * 3.0f + 1.25f);
            f32 startY = npc->moveStart.get_y();
            f32 endY = npc->moveEnd.get_y();
            math::Vec3 span = npc->moveEnd - npc->moveStart;
            f32 reach = math::Vec3(span.get_x(), 0.0f, span.get_z()).Length();
            f32 angle = math::CalcDir(endY - startY, -reach);
            f32 apexY = std::fmax(startY, endY) + top;
            if (angle > 180.0f) {
                angle -= 180.0f;
            }
            f32 along = angle / 90.0f * 0.5f + 0.5f;
            math::Vec3 apex(along * npc->moveEnd.get_x() + (1.0f - along) * npc->moveStart.get_x(), apexY,
                            along * npc->moveEnd.get_z() + (1.0f - along) * npc->moveStart.get_z());
            f32 rise = (apex - npc->moveStart).Length();
            f32 fall = (npc->moveEnd - apex).Length();
            npc->jumpA = rise / (rise + fall);
            npc->jumpB = top;
            break;
        }
        f32 t = static_cast<f32>(elapsed) / static_cast<f32>(total);
        f32 hump = 0.0f;
        if (total >= 150) {
            // The hop: up and down once every 500 ms, from nothing over the first 67 ms and back to
            // nothing over the last.
            f32 ramp = total - 67 >= elapsed ? 1.0f : static_cast<f32>(total - elapsed) / 67.0f;
            f32 amp = elapsed > 66 ? ramp : static_cast<f32>(elapsed) / 67.0f;
            f32 phase = std::fmod(static_cast<f32>(elapsed) + std::round(npc->lag * npc->jumpA), npc->jumpA);
            math::bezier::EasingParam ease(math::bezier::CurveType_Sine, math::bezier::EaseType_EaseInOut);
            f32 height;
            if (phase < 0.0f) {
                height = math::bezier::Evaluate<f32>(0.0f, 0.5f, ease);
            } else {
                f32 u = phase <= npc->jumpA ? phase / npc->jumpA : npc->jumpA;
                if (u < 0.5f) {
                    height = math::bezier::Evaluate<f32>(u, 0.5f, ease);
                } else {
                    f32 top = math::bezier::Evaluate<f32>(0.5f, 0.5f, ease);
                    height = top - math::bezier::Evaluate<f32>(u - 0.5f, 0.5f, ease);
                }
            }
            hump = amp * ((height - 0.5f) * 1.2f);
        }
        npc->pos = math::Vec3(0.0f, hump, 0.0f) + (npc->moveEnd * (1.0f - t) + npc->moveStart * t);
        break;
    }
    case MODE_LEAP_END: {
        s32 elapsed = GetElapsed(npc);
        s32 total = npc->subMode;
        if (total - elapsed <= 0) {
            // Back where it started: not counted any more.
            npc->pos = npc->moveEnd;
            g_BodyAttackCount--;
            g_BodyAttackHits--;
            npc->mode = MODE_STAY;
            break;
        }
        f32 t = static_cast<f32>(elapsed) / static_cast<f32>(total);
        f32 split = npc->jumpA;
        f32 longer = split < 0.5f ? 1.0f - split : split;
        f32 shorter = 1.0f - longer;
        f32 y;
        if (t <= split) {
            // Up to the top of the arc.
            math::bezier::EasingParam ease(math::bezier::CurveType_Quadratic, math::bezier::EaseType_EaseOut);
            f32 e;
            if (split < 0.5f) {
                f32 from = longer - shorter;
                f32 base = math::bezier::Evaluate<f32>(from, longer, ease);
                e = (math::bezier::Evaluate<f32>(t + from, longer, ease) - base) / (1.0f - base);
            } else {
                e = math::bezier::Evaluate<f32>(t, longer, ease);
            }
            y = (1.0f - e) * npc->moveStart.get_y() + e * npc->jumpB;
        } else {
            // Down from it.
            math::bezier::EasingParam ease(math::bezier::CurveType_Quadratic, math::bezier::EaseType_EaseIn);
            f32 rest = t - split;
            f32 e;
            if (split < 0.5f) {
                e = math::bezier::Evaluate<f32>(rest, longer, ease);
            } else {
                f32 end = math::bezier::Evaluate<f32>(shorter, longer, ease);
                e = math::bezier::Evaluate<f32>(rest, longer, ease) / end;
            }
            y = (1.0f - e) * npc->jumpB + e * npc->moveEnd.get_y();
        }
        npc->pos = math::Vec3((1.0f - t) * npc->moveStart.get_x() + t * npc->moveEnd.get_x(), y,
                              (1.0f - t) * npc->moveStart.get_z() + t * npc->moveEnd.get_z());
        break;
    }
    case MODE_LEAVE: {
        // A short step away from the middle.
        math::Vec3 away = npc->pos + LeaveOffset();
        away.set_y(0.0f);
        away.Normalize();
        npc->startTime = pouch::g_PouchData->fieldTime;
        npc->mode = MODE_LEAVE_TURN;
        npc->subMode = 50;
        npc->moveStart = npc->pos;
        npc->moveEnd = npc->pos + away * g_LeaveDistance;
        break;
    }
    case MODE_LEAVE_TURN: {
        s32 elapsed = GetElapsed(npc);
        if (elapsed < npc->subMode) {
            npc->pos = LeavePos(npc, 4, elapsed);
        } else {
            // Then the run off, 15 further.
            npc->pos = npc->moveEnd;
            npc->startTime = pouch::g_PouchData->fieldTime;
            npc->mode = MODE_LEAVE_RUN;
            npc->subMode = 6000;
            math::Vec3 away = npc->moveEnd + LeaveOffset();
            away.set_y(0.0f);
            away.Normalize();
            npc->moveStart = npc->moveEnd;
            npc->moveEnd = npc->moveStart + away * 15.0f;
        }
        break;
    }
    case MODE_LEAVE_RUN: {
        s32 elapsed = GetElapsed(npc);
        if (elapsed < npc->subMode) {
            npc->pos = LeavePos(npc, 0, elapsed);
        } else {
            npc->pos = npc->moveEnd;
            npc->mode = MODE_LEAVE_END;
        }
        break;
    }
    default:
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
        for (;;) {
            s32 angle = std::uniform_int_distribution<u32>(0, 359)(muj_20::g_Random);
            // The ring is farther out towards the back (180 degrees).
            s32 off = std::abs(180 - angle);
            s32 outer = 630;
            if (off < 70) {
                outer = ((70 - off) * 1000) / 70 + 630;
            }
            f32 rad = static_cast<f32>(angle) * 6.2831855f / 360.0f;
            f32 s = math::SinRad(rad);
            f32 c = math::CosRad(rad);
            f32 k = c < 0.0f ? 0.5f : 0.64f;
            f32 innerZ = k * 300.0f;
            startX = (s * 270.0f + 0.0f) * 0.1f;
            startZ = (c * innerZ - 100.0f) * 0.1f;
            f32 outerX = static_cast<f32>(outer) * 0.9f;
            f32 outerZ = k * static_cast<f32>(outer);
            endX = (outerX * s + 0.0f) * 0.1f;
            endZ = (c * outerZ - 100.0f) * 0.1f;
            len = math::Vec3Static::Distance(math::Vec3(startX, 0.0f, startZ), math::Vec3(endX, 0.0f, endZ));
            r = static_cast<f32>(static_cast<s32>(std::uniform_int_distribution<u32>(0, 65)(muj_20::g_Random)));
            if (len >= r) {
                break;
            }
        }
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
            math::Quat rot = math::Quat::SetRotationArc(math::Vec3(0.0f, 0.0f, 1.0f), dir);
            npc->moveStart = hit_pos + rot.Rotate(math::Vec3(rx * 3.0f, 0.0f, rz * 3.0f));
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
