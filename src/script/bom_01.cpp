// The script namespace `bom_01`.

#include <cmath>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/util/util_MathEst.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/angle.h"
#include "wld/fld/nannpc.h"

namespace math {
// FAKE: defined in src/math/math.cpp, so that updateCrowd's tilt inlines it only at the link.
f32 SinCosReduced(f32* pOutSin, f32* pOutCos, f32 radian, f32 lower, f32 halfPi, f32 sin0, f32 cos0);
}  // namespace math

namespace bom_01 {

/** The bob-ombs' motions: each distinct motion of the crowd's entries, and the entries that use it. */
struct BomAnime {
    char m_Name[0xc];
    s32 m_First;  // 0xc
    s32 m_Last;   // 0x10
};

/** One bob-omb of the crowd (0x50 bytes), next to its MassNpc. */
struct BomOne {
    s8 m_State;      // 0x0: BOM_STATE_*
    u8 m_NextState;  // 0x1: taken when a jump lands
    u8 pad_2[0x10 - 0x2];
    math::Vec3 m_Target;  // 0x10: where a jump lands
    f32 m_Speed;     // 0x20: on the XZ plane, per frame
    f32 m_Gravity;   // 0x24
    s16 m_Frames;    // 0x28: the frames a jump has left
    u8 pad_2a[0x2c - 0x2a];
    f32 m_SpeedY;    // 0x2c
    f32 m_Wait;      // 0x30
    u8 pad_34[0x40 - 0x34];
    bool m_Turn;     // 0x40: the bob-omb turns while it jumps
    u8 pad_41;
    s16 m_TurnFrames;  // 0x42
    f32 m_TurnRotY;    // 0x44: the roll it starts the turn with
    f32 m_TurnDir;     // 0x48: the direction it turns to
    f32 m_TurnFrom;    // 0x4c: the direction it turns from
};
static_assert(sizeof(BomOne) == 0x50, "BomOne layout");

// The bob-ombs' states. Names invented.
const u8 BOM_STATE_COME = 0;       // walks to the point where they gather
const u8 BOM_STATE_CLIMB_1 = 1;    // jumps up round that point, higher each time
const u8 BOM_STATE_CLIMB_2 = 2;
const u8 BOM_STATE_CLIMB_3 = 3;
const u8 BOM_STATE_CLIMB_TOP = 4;  // jumps to its place, turning in the air
const u8 BOM_STATE_SETTLE = 5;
const u8 BOM_STATE_STAY = 6;       // check_bom1000_all_stay waits for all of them
const u8 BOM_STATE_JUMP = 100;     // in the air; m_NextState follows
const u8 BOM_STATE_HIDDEN = 0x7e;  // below the map until m_Wait is over (evt_bom1000)
const u8 BOM_STATE_FALL = 0x7f;    // falls and sways (bom_fall)

const s32 BOM_MAX = 1000;
const s32 BOM_ANIME_MAX = 8;

/** The bob-ombs' work (0x13930 bytes; the crowd's set-up allocates it). */
struct BomWork {
    u16 m_Flags;  // BOM_DISP_OFF hides them
    u8 pad_2[0x4 - 0x2];
    s32 m_Num;    // 0x4
    BomAnime m_Animes[BOM_ANIME_MAX];  // 0x8
    s32 m_AnimeNum;  // 0xa8
    u8 pad_ac[0xb0 - 0xac];
    BomOne m_Boms[BOM_MAX];  // 0xb0
};
static_assert(sizeof(BomWork) == 0x13930, "BomWork layout");

const u16 BOM_DISP_OFF = 1;

/** A block of the script nodes' table (0x10 bytes each). */
struct Bom {
    BomWork* m_Disp;
    s32 m_Used;
};

// Kept (possibly original): hidden visibility. The original defines the bob-ombs in this file.
extern __attribute__((visibility("hidden"))) Bom* g_Bom;
/** Unknown: this is the script nodes' table, whose blocks have 0x20 bytes where they are set up. */
extern __attribute__((visibility("hidden"))) Bom g_ScriptNodes[0x400];

/** The crowd's hooks (evt_bom1000 and bom1000_minnnanokoe). */
void prepareCrowd();
void updateCrowd();
void prepareStayCrowd();
/** Jumps bob-omb `index` to (`x`, `y`, `z`) at `speed`, then it takes the state `next`. */
void JumpTo(f32 x, f32 y, f32 z, f32 speed, f32 gravity, s32 index, u8 next);
/** Jumps bob-omb `index` in place, then it stays. */
void Hop(s32 index);

}  // namespace bom_01

/** The crowd's entries, filled by the events that set the crowd up. */
static wld::fld::nannpc::Entry s_Entries[51];
/**
 * The point the staying bob-ombs gather round, and the route the walking ones go round, ended by a zero
 * point.
 */
static math::Vec3 s_StayCenter(44.5f, 0.0f, 0.0f);
static math::Vec3 s_Route[] = {
    math::Vec3(-4.3f, 0.0f, 20.2f),  math::Vec3(-4.3f, 0.0f, -20.2f), math::Vec3(24.3f, 0.0f, -48.85f),
    math::Vec3(60.3f, 0.0f, -48.85f), math::Vec3(93.3f, 0.0f, -20.2f), math::Vec3(93.3f, 0.0f, 20.2f),
    math::Vec3(65.1f, 0.0f, 49.23f), math::Vec3(23.7f, 0.0f, 49.23f), math::Vec3(-4.3f, 0.0f, 20.2f),
    math::Vec3(0.0f, 0.0f, 0.0f),
};

static const char* const BOM_NAME = "ボム兵";
static const char* const PARA_BOM_NAME = "パラシュートボム";

/** A random number from `min` to `max` in 32768 steps. */
static inline f32 RandStep(f32 min, f32 max) {
    return (math::Randi(0, 0x7fff) * (max - min)) / 32767.0f + min;
}

/** A random frame of motion `anime` for the crowd NPC `npc`. */
static void SetRandomAnime(wld::fld::nannpc::MassNpc& npc, const char* anime) {
    bom_01::BomWork* work = bom_01::g_Bom->m_Disp;
    bom_01::BomAnime* e = work->m_Animes;
    for (s32 i = 0; i < work->m_AnimeNum; i++) {
        if (std::strcmp(e->m_Name, anime) == 0) {
            npc.texId = math::Randi(e->m_First, e->m_Last);
            break;
        }
        e++;
    }
}

/** Takes a free script node for the bob-ombs' work and groups the crowd's entries by motion. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static __attribute__((always_inline)) inline bom_01::BomWork* AllocWork() {
    s32 i = 0;
    while (bom_01::g_ScriptNodes[i].m_Disp != nullptr) {
        i++;
    }
    bom_01::Bom* node = &bom_01::g_ScriptNodes[i];
    bom_01::BomWork* work =
        static_cast<bom_01::BomWork*>(mem::g_Manager->Alloc(sizeof(bom_01::BomWork) + 0x10, 0x20, 0));
    node->m_Disp = work;
    bom_01::g_ScriptNodes[i].m_Used = 1;
    bom_01::g_Bom = node;
    std::memset(work, 0, sizeof(bom_01::BomWork));
    work->m_Num = wld::fld::nannpc::GetMassWork().num;

    bom_01::BomWork* anim = bom_01::g_Bom->m_Disp;
    char name[32];
    name[0] = '\0';
    anim->m_AnimeNum = -1;
    s32 count = 0;
    if (s_Entries[0].chr != nullptr) {
        s32 first;
        s32 index = -1;
        s32 i = 0;
        for (const wld::fld::nannpc::Entry* e = s_Entries; e->chr != nullptr; e++, i++) {
            if (std::strcmp(e->anime, name) != 0) {
                std::strcpy(name, e->anime);
                index = ++anim->m_AnimeNum;
                first = i;
            }
            std::strcpy(anim->m_Animes[index].m_Name, name);
            index = anim->m_AnimeNum;
            anim->m_Animes[index].m_First = first;
            anim->m_Animes[index].m_Last = i;
        }
        count = index + 1;
    }
    anim->m_AnimeNum = count;
    return work;
}

/**
 * Drops the whole crowd of bob-ombs: each starts falling from a random point of the box between `vPosA` and
 * `vPosB`, facing left or right at random.
 */
static void bom_fall(const math::Vec3& vPosA, const math::Vec3& vPosB) {
    bom_01::BomWork* work = bom_01::g_Bom->m_Disp;
    if (work->m_Num > 0) {
        wld::fld::nannpc::MassNpc* npcs = wld::fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < work->m_Num; i++, npcs++) {
            work->m_Boms[i].m_State = bom_01::BOM_STATE_FALL;
            wld::fld::nannpc::MassNpc& npc = *npcs;
            f32 x = math::Randf(vPosA.get_x(), vPosB.get_x());
            f32 y = math::Randf(vPosA.get_y(), vPosB.get_y());
            f32 z = math::Randf(vPosA.get_z(), vPosB.get_z());
            npc.rotZ = 0.0f;
            npc.pos = math::Vec3(x, y, z);
            npc.dir = math::Randf(1000.0f) < 500.0f ? 90.0f : 270.0f;
            SetRandomAnime(wld::fld::nannpc::GetMassWork().table[i], "N_WaitB1");
        }
    }
    as::Context::current()->done();
}

/** Sets up the crowd of 1000 walking bob-ombs. */
static void evt_bom1000() {
    std::memset(&s_Entries[0].frame, 0, sizeof(s_Entries) - 0x10);
    for (s32 i = 0; i < 10; i++) {
        s_Entries[i] = {BOM_NAME, "N_RunA1", i * 2.0f};
    }
    for (s32 i = 0; i < 20; i++) {
        s_Entries[10 + i] = {PARA_BOM_NAME, "N_WaitB1", i * 6.0f};
    }
    for (s32 i = 0; i < 20; i++) {
        s_Entries[30 + i] = {BOM_NAME, "N_WaitA1", i * 2.0f};
    }
    s_Entries[50].chr = nullptr;
    wld::fld::nannpc::SetupWithCount(bom_01::BOM_MAX, s_Entries, bom_01::prepareCrowd, bom_01::updateCrowd, nullptr);
    as::Context::current()->done();
}

/** Whether every bob-omb of the crowd is standing still. */
// FAKE: the loop sits in a helper of its own; written in place, both exits keep its counter.
static bool bom_all_stay(bom_01::BomWork* work) {
    for (s32 i = 0; i < work->m_Num; i++) {
        if (work->m_Boms[i].m_State != bom_01::BOM_STATE_STAY) {
            return false;
        }
    }
    return true;
}

/** Whether all 1000 bob-ombs have come to rest. */
static bool check_bom1000_all_stay() {
    as::Context::current()->done();
    return bom_all_stay(bom_01::g_Bom->m_Disp);
}

/**
 * The position of the bob-omb that speaks next, from the left (`mode` 0) or right half of the crowd, and the
 * next speaker of that half (`x`, among 14).
 */
static void bom1000_msg(s32& mode, s32& x, math::Vec3& vPos) {
    s32 base = 42;
    if (mode != 0) {
        base = 140;
    }
    mode = mode == 0;
    s32 index = base + x;
    x = (math::Randi(0, 1) * 4 + x + 4) % 14;
    wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
    vPos = math::Vec3(npc.pos.get_x(), 0.0f, npc.pos.get_z());
    as::Context::current()->done();
}

/** Marks the bob-omb crowd as not shown; its jumps are then silent too. */
static void bom_01_bom_disp_off() {
    bom_01::g_Bom->m_Disp->m_Flags |= bom_01::BOM_DISP_OFF;
    as::Context::current()->done();
}

/** Shows the bob-omb crowd again. */
static void bom_01_bom_disp_on() {
    bom_01::g_Bom->m_Disp->m_Flags &= ~bom_01::BOM_DISP_OFF;
    as::Context::current()->done();
}

/** A random bob-omb that is not jumping hops. */
static void bom1000_jump() {
    bom_01::BomWork* work = bom_01::g_Bom->m_Disp;
    s32 index = math::Randi(0, 0x7fff) % work->m_Num;
    if (work->m_Boms[index].m_State != bom_01::BOM_STATE_JUMP) {
        bom_01::Hop(index);
    }
    as::Context::current()->done();
}

/** Every `nDivide`th bob-omb from `nNumber` that is not jumping hops. */
static void bom1000_all_jump(const s32& nDivide, const s32& nNumber) {
    bom_01::BomWork* work = bom_01::g_Bom->m_Disp;
    if (work->m_Num > nNumber) {
        s32 i = nNumber;
        do {
            if (work->m_Boms[i].m_State != bom_01::BOM_STATE_JUMP) {
                bom_01::Hop(i);
            }
            i += nDivide;
        } while (i < work->m_Num);
    }
    as::Context::current()->done();
}

/** Sets up the crowd of 250 bob-ombs gathered round the centre. */
static void bom1000_minnnanokoe() {
    std::memset(&s_Entries[0].frame, 0, sizeof(s_Entries) - 0x10);
    for (s32 i = 0; i < 10; i++) {
        s_Entries[i] = {BOM_NAME, "N_WaitA1", i * 4.0f};
    }
    for (s32 i = 0; i < 20; i++) {
        s_Entries[10 + i] = {BOM_NAME, "N_RunA1", i * 2.0f};
    }
    s_Entries[30].chr = nullptr;
    wld::fld::nannpc::SetupWithCount(250, s_Entries, bom_01::prepareStayCrowd, bom_01::updateCrowd, nullptr);
    as::Context::current()->done();
}

/** Removes the bob-omb crowd. */
static void evt_ext_reset() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

/** The route ends at a zero point. */
static inline bool IsRouteEnd(const math::Vec3& p) {
    return p.get_x() == 0.0f && p.get_y() == 0.0f && p.get_z() == 0.0f;
}

/** The distance between two route points. */
static inline f32 RouteDistance(const math::Vec3& a, const math::Vec3& b) {
    f32 dx = b.get_x() - a.get_x();
    f32 dy = b.get_y() - a.get_y();
    f32 dz = b.get_z() - a.get_z();
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

/** Clears the fall and the state of bob-omb `index`. */
static inline void ResetBom(bom_01::BomOne* boms, s32 index) {
    boms[index].m_SpeedY = 0.0f;
    boms[index].m_Gravity = 0.0f;
    boms[index].m_State = bom_01::BOM_STATE_COME;
}

/** Sets what bob-omb `index` is doing (BOM_STATE_*). */
static inline void SetState(bom_01::BomOne* boms, s32 index, u8 state) {
    boms[index].m_State = state;
}

/** Sets how long bob-omb `index` waits. */
static inline void SetWait(bom_01::BomOne* boms, s32 index, f32 wait) {
    boms[index].m_Wait = wait;
}

/** Each bob-omb walks round the route from a random point of it, hidden below the map. */
void bom_01::prepareCrowd() {
    BomWork* work = AllocWork();
    wld::fld::nannpc::MassNpc* npcs = wld::fld::nannpc::GetMassWork().table.get();
    BomOne* boms = work->m_Boms;
    for (s32 i = 0; i < work->m_Num; i++, npcs++) {
        wld::fld::nannpc::MassNpc& npc = *npcs;
        ResetBom(boms, i);
        npc.flags |= EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera | EXTPOSE_FLAG_ShadowOff;
        npc.mtx = math::Mtx43::Identity();
        SetState(boms, i, BOM_STATE_HIDDEN);
        SetWait(boms, i, RandStep(0.0f, 133.33333f));

        // A random point along the route.
        f32 rate = RandStep(0.0f, 1.0f);
        if (rate < 0.0f) {
            for (;;) {
                rate += 1.0f;
                if (rate >= 0.0f) {
                    break;
                }
            }
        } else if (rate >= 1.0f) {
            for (;;) {
                rate -= 1.0f;
                if (rate < 1.0f) {
                    break;
                }
            }
        }
        f32 length = 0.0f;
        for (s32 j = 0;; j++) {
            const math::Vec3& cur = s_Route[j];
            math::Vec3 next = s_Route[j + 1];
            if (IsRouteEnd(cur) || IsRouteEnd(next)) {
                break;
            }
            length += RouteDistance(cur, next);
        }
        s32 segment = -1;
        f32 from = 0.0f;
        f32 to = 0.0f;
        for (s32 j = 0;; j++) {
            from = to;
            const math::Vec3& cur = s_Route[j];
            math::Vec3 next = s_Route[j + 1];
            if (IsRouteEnd(cur) || IsRouteEnd(next)) {
                from = 0.0f;
                math::Vec3 a = s_Route[0];
                math::Vec3 b = s_Route[1];
                math::Vec3 d = b - a;
                to = std::sqrt(d.get_x() * d.get_x() + d.get_y() * d.get_y() + d.get_z() * d.get_z());
                segment = 0;
                break;
            }
            segment++;
            to = from + RouteDistance(cur, next);
            if (rate * length < to) {
                break;
            }
        }
        f32 t = (rate * length - from) / (to - from);
        math::Vec3 a = s_Route[segment];
        math::Vec3 b = s_Route[segment + 1];
        math::Vec3 d = b - a;
        f32 x = a.get_x();
        f32 z = a.get_z();
        npc.pos = math::Vec3(x + t * d.get_x(), -1000.0f, z + t * d.get_z());
        SetRandomAnime(wld::fld::nannpc::GetMassWork().table[i], "N_RunA1");
    }
}

/** `angle` wrapped into [0, 360) by whole turns. */
static inline f32 Turn360(f32 angle) {
    if (angle < 0.0f) {
        for (;;) {
            angle += 360.0f;
            if (angle >= 0.0f) {
                break;
            }
        }
    } else if (angle >= 360.0f) {
        for (;;) {
            angle -= 360.0f;
            if (angle < 360.0f) {
                break;
            }
        }
    }
    return angle;
}

/** An angle in [0, 360) as one in [-180, 180). */
static inline f32 Signed180(f32 angle) {
    if (angle >= 180.0f) {
        angle -= 360.0f;
    }
    return angle;
}

/**
 * The direction a bob-omb jumps in round the stay point, from the direction it stands in: a random one in a
 * window `Half` wide to either side of the arc's middle (`End` + its curve, which rises to `Reach` over
 * `Span` degrees; `Pass` is where the curve's input is cut, 0 for none).
 */
template <s32 Reach, s32 Span, s32 End, s32 Half, s32 Pass>
static inline f32 JumpDirection(f32 angle) {
    f32 start = Turn360(angle - 60.0f);
    if (Pass != 0) {
        f32 t = Signed180(start);
        f32 pass = static_cast<f32>(Pass);
        if (t >= 0.0f && t < pass) {
            start = 0.0f;
        } else {
            start = t - pass;
        }
        if (t > -pass && t <= 0.0f) {
            start = -2.0f * pass;
        }
        start = Turn360(start);
    }
    f32 mid = IntplValue(0.0f, static_cast<f32>(Reach), 0, static_cast<s32>(start * 65536.0f), Span * 65536,
                         false) +
              static_cast<f32>(End);
    f32 half = static_cast<f32>(Half);
    f32 low = mid - half;
    f32 high = mid + half;
    f32 gap = Signed180(Turn360(mid - angle));
    if (gap < -half) {
        low = mid;
    } else {
        if (gap > half) {
            high = mid;
        } else if (gap <= 0.0f) {
            low = angle - half;
        } else if (gap >= 0.0f) {
            high = angle + half;
        }
    }
    // The window is kept inside the arc.
    const f32 base = static_cast<f32>(End - 60);
    const f32 inner = static_cast<f32>(End - 120);
    f32 from = Turn360((low - 60.0f) - base) > static_cast<f32>(Reach) ? static_cast<f32>(End) : low;
    f32 to = Turn360((high - 60.0f) + base) < static_cast<f32>(End) + inner ? -inner : high;
    return Turn360(from + RandStep(0.0f, Turn360(to - from)));
}

/**
 * Returns the closest point on [a, b] to (x, y, z), or sentinel (99999.9f) if projection lies outside [0,
 * 1].
 */
static inline math::Vec3 NearestPointOnLineSegment(f32 x, f32 y, f32 z, const math::Vec3& a, const math::Vec3& b) {
    f32 dx = b.get_x() - a.get_x();
    f32 dy = b.get_y() - a.get_y();
    f32 dz = b.get_z() - a.get_z();
    f32 t = ((x - a.get_x()) * dx + (y - a.get_y()) * dy + (z - a.get_z()) * dz) / (dx * dx + dy * dy + dz * dz);
    if (t < 0.0f || t > 1.0f) {
        return math::Vec3(99999.9f, 99999.9f, 99999.9f);
    }
    if (t <= 0.0f) {
        return a;
    }
    if (t >= 1.0f) {
        return b;
    }
    return math::Vec3(a.get_x() + t * dx, a.get_y() + t * dy, a.get_z() + t * dz);
}

/** One frame of the crowd of Bob-ombs. */
void bom_01::updateCrowd() {
    BomWork* work = g_Bom->m_Disp;
    // FAKE: case 3's math::SinDeg(-40.0f) and math::CosDeg(-40.0f) are written out: the constants are
    // read here and the angle is reduced before the test of m_Num.
    const f32 pi = nn::util::detail::FloatPi;
    const f32 degree180 = nn::util::detail::FloatDegree180;
    const f32 minusPi = -pi;
    const f32 divided2Pi = nn::util::detail::Float1Divided2Pi;
    const f32 pi2 = nn::util::detail::Float2Pi;
    const f32 degree = pi / degree180;
    const f32 halfPi = nn::util::detail::FloatPiDivided2;
    const f32 minusHalfPi = -halfPi;
    const f32 radian = degree * -40.0f;
    const f32 rounding = radian >= 0.0f ? 0.5f : -0.5f;
    const f32 turned = radian - pi2 * static_cast<f32>(static_cast<s32>(radian * divided2Pi + rounding));
    const f32 lower = turned < minusHalfPi ? minusPi - turned : turned;
    const f32 sin0 = nn::util::detail::SinCoefficients[0];
    const f32 cos0 = nn::util::detail::CosCoefficients[0];
    if (work->m_Num <= 0) {
        return;
    }
    wld::fld::nannpc::MassNpc* npcPtr = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < work->m_Num; i++, npcPtr++) {
        BomOne& bom = work->m_Boms[i];
        wld::fld::nannpc::MassNpc& npc = *npcPtr;
        math::Vec3 pos = npc.pos;
        math::Vec3 center = s_StayCenter + math::Vec3();
        f32 posY = pos.get_y();
        switch (bom.m_State) {
        case BOM_STATE_COME: {
            // Walks to the stay point; within 28 of it the bob-omb starts jumping round it.
            math::Vec3 npcPos(pos.get_x(), pos.get_y(), pos.get_z());
            f32 dist = (center - npcPos).Length();
            if ((std::isnan(dist) ? 0.0f : dist) > 28.0f) {
                math::Vec3 toCenter;
                toCenter = center - npcPos;
                toCenter.Normalize();
                npc.pos = npcPos + toCenter * (pouch::g_PouchData->fieldTimeStep * 0.3f);
                npc.dir = wld::AngleABf(0.0f, 0.0f, npc.pos.get_x() - center.get_x(), npc.pos.get_z() - center.get_z());
            } else {
                bom.m_State = BOM_STATE_CLIMB_1;
            }
            break;
        }
        case BOM_STATE_CLIMB_1: {
            // A jump to a random point of the arc round the stay point.
            f32 angle = wld::AngleABf(0.0f, 0.0f, pos.get_x() - center.get_x(), pos.get_z() - center.get_z());
            f32 around = JumpDirection<220, 360, 130, 20, 0>(angle);
            f32 radius = RandStep(16.0f, 19.0f);
            math::Vec3 target = s_StayCenter + math::Vec3(radius * math::SinDeg(around), 15.0f,
                                                          radius * -math::CosDeg(around));
            f32 speed = RandStep(0.3f, 0.4f) * 0.7f;
            f32 gravity = RandStep(0.01f, 0.02f);
            JumpTo(target.get_x(), target.get_y(), target.get_z(), speed, gravity, i, BOM_STATE_CLIMB_2);
            break;
        }
        case BOM_STATE_CLIMB_2: {
            f32 angle = wld::AngleABf(0.0f, 0.0f, pos.get_x() - center.get_x(), pos.get_z() - center.get_z());
            f32 around = JumpDirection<140, 220, 170, 45, 70>(angle);
            f32 radius = RandStep(13.0f, 14.0f);
            math::Vec3 target = s_StayCenter + math::Vec3(radius * math::SinDeg(around), 36.0f,
                                                          radius * -math::CosDeg(around)) +
                                math::Vec3(4.0f, 0.0f, 0.0f);
            f32 speed = RandStep(0.3f, 0.4f) * 0.7f;
            f32 gravity = RandStep(0.01f, 0.02f);
            JumpTo(target.get_x(), target.get_y(), target.get_z(), speed, gravity, i, BOM_STATE_CLIMB_3);
            break;
        }
        case BOM_STATE_CLIMB_3: {
            f32 angle = wld::AngleABf(0.0f, 0.0f, pos.get_x() - center.get_x(), pos.get_z() - center.get_z());
            f32 around = JumpDirection<60, 140, 210, 45, 110>(angle);
            f32 radius = RandStep(14.5f, 15.0f);
            f32 height = RandStep(36.0f, 37.0f);
            f32 offset = height - 26.0f;
            // The ring of points is tilted 40 degrees.
            // FAKE: s and c are math::SinDeg(-40.0f) and math::CosDeg(-40.0f), written out.
            f32 c;
            f32 s2;
            const f32 s = math::SinCosReduced(&s2, &c, turned, lower, halfPi, sin0, cos0);
            f32 sinA = math::SinDeg(around);
            f32 cosA = math::CosDeg(around);
            math::Vec3 ring(c * sinA - s2 * 0.0f, c * 0.0f + s * sinA, -cosA);
            math::Vec3 onRing = s_StayCenter + ring * radius;
            math::Vec3 target = math::Vec3(offset, height, 0.0f) + onRing;
            f32 speed = RandStep(0.3f, 0.4f) * 0.7f;
            f32 gravity = RandStep(0.01f, 0.02f);
            JumpTo(target.get_x(), target.get_y(), target.get_z(), speed, gravity, i, BOM_STATE_CLIMB_TOP);
            break;
        }
        case BOM_STATE_CLIMB_TOP: {
            // A free point on the stage, on its slope: the points that are not within 7.5 of it
            // are drawn again.
            f32 x;
            f32 y;
            f32 z;
            for (;;) {
                x = RandStep(45.25f, 69.25f);
                y = RandStep(32.0f, 56.0f);
                z = RandStep(-12.0f, 12.0f);
                math::Vec3 near = NearestPointOnLineSegment(x, y, z, math::Vec3(51.0f, 37.0f, 0.0f),
                                                            math::Vec3(63.5f, 51.0f, 0.0f));
                if (near.get_x() == 99999.9f) {
                    continue;
                }
                f32 dx = near.get_x() - x;
                f32 dy = near.get_y() - y;
                f32 dz = near.get_z() - z;
                if (dx * dx + dy * dy + dz * dz <= 56.25f) {
                    break;
                }
            }
            f32 speed = RandStep(3.0f, 3.0f) * 0.1f;
            f32 gravity = RandStep(0.1f, 0.1f) * 0.1f;
            JumpTo(x, y, z, speed, gravity, i, BOM_STATE_SETTLE);
            BomOne& jumping = g_Bom->m_Disp->m_Boms[i];
            wld::fld::nannpc::MassNpc& jumpNpc = wld::fld::nannpc::GetMassWork().table[i];
            jumping.m_Turn = true;
            jumping.m_TurnFrames = jumping.m_Frames;
            jumping.m_TurnRotY = math::Randf(360.0f) - 180.0f;
            jumping.m_TurnDir = math::Randf(1000.0f) < 500.0f ? 90.0f : 270.0f;
            jumping.m_TurnFrom = jumpNpc.dir;
            break;
        }
        case BOM_STATE_SETTLE:
            SetRandomAnime(wld::fld::nannpc::GetMassWork().table[i], "N_WaitA1");
            bom.m_State = BOM_STATE_STAY;
            break;
        case BOM_STATE_JUMP: {
            // One frame of the jump: up and down by gravity, along the ground to the target.
            f32 dt = pouch::g_PouchData->fieldTimeStep;
            const f32 fall = -bom.m_Gravity;
            f32 y = posY + dt * bom.m_SpeedY;
            f32 accel = dt * fall;
            npc.pos.set_y((dt * accel) * 0.5f + y);
            bom.m_SpeedY += accel;
            const f32 fromX = npc.pos.get_x();
            const f32 fromZ = npc.pos.get_z();
            f32 angle = wld::AngleABf(0.0f, 0.0f, bom.m_Target.get_x() - fromX, bom.m_Target.get_z() - fromZ);
            f32 step = dt * bom.m_Speed;
            f32 rad = angle * math::PI / 180.0f;
            npc.pos.set_x(npc.pos.get_x() + step * nn::util::SinEst(rad));
            npc.pos.set_z(npc.pos.get_z() - step * nn::util::CosEst(rad));
            if (bom.m_Turn) {
                npc.rotZ = math::intplGetValue(0, bom.m_TurnRotY, 0.0f, static_cast<f32>(bom.m_Frames),
                                               static_cast<f32>(bom.m_TurnFrames));
                npc.rotCenterY = 1.2f;
                f32 t = static_cast<f32>(5 - bom.m_Frames) / 5.0f;
                t = std::fmin(std::fmax(t, 0.0f), 1.0f);
                npc.dir = math::intplGetValue(0, bom.m_TurnFrom, bom.m_TurnDir, t, 1.0f);
            }
            bom.m_Frames -= static_cast<s16>(dt);
            if (bom.m_Frames < 0) {
                npc.pos = bom.m_Target;
                if (bom.m_Turn) {
                    npc.rotCenterY = 1.2f;
                    npc.rotZ = bom.m_TurnRotY;
                    npc.dir = bom.m_TurnDir;
                }
                bom.m_State = bom.m_NextState;
            }
            break;
        }
        case BOM_STATE_HIDDEN:
            bom.m_Wait -= pouch::g_PouchData->fieldTimeStep;
            if (bom.m_Wait < 0.0f) {
                bom.m_State = BOM_STATE_COME;
                npc.pos.set_y(0.0f);
            }
            break;
        case BOM_STATE_FALL:
            if (posY > -1000.0f) {
                f32 dt = pouch::g_PouchData->fieldTimeStep;
                npc.pos.set_y(posY + dt * -0.2f);
                math::Mtx43 mtx = math::Mtx43::Identity();
                f32 sway = nn::util::SinEst(static_cast<f32>(static_cast<u32>(pouch::g_PouchData->vCount + i)) / 100.0f) * 10.0f;
                math::Mtx43 rot;
                rot.SetRotateAxis('z', sway);
                // Kept (possibly original): the identity matrix is asked for once more; its value is not used.
                static_cast<void>(math::Mtx43::Identity());
                math::Vec3 drop;
                drop.set_y(-2.0f * dt);
                mtx.set_axis_w(drop);
                rot = rot * mtx;
                math::Vec3 cur = npc.pos;
                math::Vec3 up;
                up.set_y(dt + dt);
                math::Vec3 moved = rot.Transform(up);
                npc.pos = cur + math::Mtx43::Identity().TransformNormal(moved);
                if (math::Randi(99) == 0) {
                    snd::se::PlayPos("", "SFX_STG7_BOMB_FALL1",
                                     snd::fnd::Vec3(npc.pos.get_x(), npc.pos.get_y(), npc.pos.get_z()),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            break;
        default:
            break;
        }
    }
}

/** Lets Bob-omb `index` jump to a point, where it goes on with state `next`. */
void bom_01::JumpTo(f32 x, f32 y, f32 z, f32 speed, f32 gravity, s32 index, u8 next) {
    BomWork* work = g_Bom->m_Disp;
    BomOne& bom = work->m_Boms[index];
    wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
    bom.m_Target = math::Vec3(x, y, z);
    bom.m_Speed = speed;
    bom.m_Gravity = gravity;
    f32 dx = x - npc.pos.get_x();
    f32 dy = y - npc.pos.get_y();
    f32 dz = z - npc.pos.get_z();
    f32 dist = std::sqrt(dx * dx + dz * dz);
    bom.m_Turn = false;
    s16 frames = static_cast<s16>(dist / bom.m_Speed);
    // The fall's share first, kept in m_SpeedY and not in a local variable.
    bom.m_SpeedY = bom.m_Gravity * frames * 0.5f;
    bom.m_NextState = next;
    bom.m_State = BOM_STATE_JUMP;
    bom.m_Frames = frames;
    bom.m_SpeedY = dy / frames + bom.m_SpeedY;
    math::Vec3 pos = npc.pos;
    npc.dir = wld::AngleABf(x, z, pos.get_x(), pos.get_z());
    if (index % 20 == 0 && (work->m_Flags & BOM_DISP_OFF) == 0) {
        snd::se::PlayPos("", "SFX_STG7_BOMB_TOGETHER2", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** Lets Bob-omb `index` hop on the spot. */
void bom_01::Hop(s32 index) {
    wld::fld::nannpc::MassNpc& npc = wld::fld::nannpc::GetMassWork().table[index];
    BomOne& bom = g_Bom->m_Disp->m_Boms[index];
    math::Vec3 target(npc.pos.get_x(), npc.pos.get_y(), npc.pos.get_z());
    bom.m_Speed = 0.0f;
    bom.m_Gravity = 0.1f * 0.1f;
    bom.m_SpeedY = 0.15f;
    bom.m_Frames = 30;
    bom.m_Target = target;
    bom.m_State = BOM_STATE_JUMP;
    bom.m_NextState = BOM_STATE_STAY;
    bool ne = pouch::GswEvent().CompareNE("STG8_16");
    if (ne && index % 5 == 0) {
        snd::se::PlayPos("", "SFX_STG7_BOMB_TOGETHER2",
                         snd::fnd::Vec3(npc.pos.get_x(), npc.pos.get_y(), npc.pos.get_z()), snd::Fade(0.0f),
                         0.0f, 1.0f);
    }
}

/** Each bob-omb stays round the centre, 7 to 20.5 away, apart from the ones before it. */
void bom_01::prepareStayCrowd() {
    BomWork* work = AllocWork();
    math::Vec3 center = s_StayCenter;
    wld::fld::nannpc::MassNpc* npcs = wld::fld::nannpc::GetMassWork().table.get();
    BomOne* boms = work->m_Boms;
    for (s32 i = 0; i < work->m_Num; i++, npcs++) {
        wld::fld::nannpc::MassNpc& npc = *npcs;
        ResetBom(boms, i);
        SetState(boms, i, BOM_STATE_STAY);
        npc.flags |= EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera;
        npc.mtx = math::Mtx43::Identity();
        math::Vec3 offset;
        f32 x;
        for (;;) {
            x = math::Randf(-20.5f, 20.5f);
            f32 z = math::Randf(-20.5f, 20.5f);
            offset.set_x(x);
            offset.set_z(z);
            f32 dist = x * x + z * z;
            if (!(dist >= 49.0f && dist <= 420.25f)) {
                continue;
            }
            bool free = true;
            for (s32 j = 0; j < i; j++) {
                const math::Vec3& other = wld::fld::nannpc::GetMassWork().table[j].pos;
                if (math::Vec3Static::DistanceSquared(
                        offset, math::Vec3(other.get_x(), other.get_y(), other.get_z()) - center) < 1.5625f) {
                    free = false;
                    break;
                }
            }
            if (free) {
                break;
            }
        }
        npc.pos = center + offset;
        npc.dir = x < 0.0f ? 270.0f : 90.0f;
        SetRandomAnime(wld::fld::nannpc::GetMassWork().table[i], "N_WaitA1");
    }
}

/** The script API of namespace `bom_01`. */
static as::RegisterGlobalFunction s_bom_01_bom_disp_off("bom_01", asFUNCTION(bom_01_bom_disp_off), "void bom_01_bom_disp_off()");
static as::RegisterGlobalFunction s_bom_01_bom_disp_on("bom_01", asFUNCTION(bom_01_bom_disp_on), "void bom_01_bom_disp_on()");
static as::RegisterGlobalFunction s_bom_fall("bom_01", asFUNCTION(bom_fall), "void bom_fall(const math::Vec3& vPosA, const math::Vec3& vPosB)");
static as::RegisterGlobalFunction s_evt_bom1000("bom_01", asFUNCTION(evt_bom1000), "void evt_bom1000()");
static as::RegisterGlobalFunction s_check_bom1000_all_stay("bom_01", asFUNCTION(check_bom1000_all_stay), "bool check_bom1000_all_stay()");
static as::RegisterGlobalFunction s_bom1000_msg("bom_01", asFUNCTION(bom1000_msg), "void bom1000_msg(as_s32& mode, as_s32& x, math::Vec3& vPos)");
static as::RegisterGlobalFunction s_bom1000_jump("bom_01", asFUNCTION(bom1000_jump), "void bom1000_jump()");
static as::RegisterGlobalFunction s_bom1000_all_jump("bom_01", asFUNCTION(bom1000_all_jump), "void bom1000_all_jump(const int& nDivide, const int& nNumber)");
static as::RegisterGlobalFunction s_bom1000_minnnanokoe("bom_01", asFUNCTION(bom1000_minnnanokoe), "void bom1000_minnnanokoe()");
static as::RegisterGlobalFunction s_evt_ext_reset("bom_01", asFUNCTION(evt_ext_reset), "void evt_ext_reset()");
