// The puni squad manager (wld::fld::sentai::puni::Manager): the lines the characters of the puni
// system walk in, and their moves against the map.

#include "wld/fld/sentai/puni/manager.h"

#include <cmath>
#include <cstring>
#include <list>

#include "math/angle.h"
#include "math/quat.h"
#include "math/vector.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/system.h"

namespace {

// The allocator of buildLines' queue: the plain (not builtin) ::operator new. With std::allocator
// clang knows the node allocation leaves the fresh list alone and folds its head; main reloads it
// after the call [FAKE, docs/FAKES.md].
template <typename T>
struct QueueAllocator {
    typedef T value_type;
    QueueAllocator() {}
    template <typename U>
    QueueAllocator(const QueueAllocator<U>&) {}
    T* allocate(size_t n) { return static_cast<T*>(::operator new(n * sizeof(T))); }
    void deallocate(T* ptr, size_t) { ::operator delete(ptr); }
    template <typename U>
    bool operator==(const QueueAllocator<U>&) const { return true; }
    template <typename U>
    bool operator!=(const QueueAllocator<U>&) const { return false; }
};

// What a hit of the punis' collision tests touched (Puni::m_HitKind): a floor, an updraft (the
// sign bit of the attribute), water (the material 'c') or anything else.
inline s32 GetHitKind(const CollisionResult& result) {
    u64 attribute = result.m_Hit.m_Attribute;
    if (attribute & 8) {
        return mri::PUNI_HIT_FLOOR;
    }
    if (static_cast<char>(result.m_Hit.m_Word28) == 'c') {
        return mri::PUNI_HIT_WATER;
    }
    return static_cast<s32>(attribute) >= 0 ? mri::PUNI_HIT_OTHER : mri::PUNI_HIT_UPDRAFT;
}

// The distance between two points.
inline f32 Distance(const math::Vec3& a, const math::Vec3& b) {
    f32 d = (a - b).Length();
    return std::isnan(d) ? 0.0f : d;
}

}  // namespace

namespace wld {
namespace fld {
namespace sentai {
namespace puni {

// 0x7100a2df6c
// 0x7100a2e000 (the deleting destructor)
Manager::~Manager() {}

// Links every character into the line tree from the first (Mario's) down: each character gets
// the nearest leader as its first follower, and the characters of the first two places a second
// one, until no leader is left (provisional name). Main reloads the queue's head after each node allocation,
// which the plain ::operator new of QueueAllocator gives; the walk is a do-while (no empty test).
// 0x7100a2eaa4
void Manager::buildLines() {
    if (m_Leaders.empty()) {
        return;
    }
    typedef std::list<mri::Puni*, QueueAllocator<mri::Puni*> > Queue;
    Queue queue;
    mri::Puni* first = mri::g_Punis;
    queue.push_back(first);
    Queue::iterator it = queue.begin();
    do {
        mri::Puni* puni = *it;
        if (puni->m_Follower == nullptr) {
            puni->m_Follower = takeNearest(puni);
        }
        if (puni->m_Target == nullptr && puni->m_Order < 2) {
            puni->m_Target = takeNearest(puni);
        }
        if (puni->m_Follower != nullptr) {
            queue.push_back(puni->m_Follower);
        }
        if (puni->m_Target != nullptr) {
            queue.push_back(puni->m_Target);
        }
        if (m_Leaders.empty()) {
            return;
        }
    } while (++it != queue.end());
    m_Leaders.clear();
}

// Takes the leader nearest to `puni` out of m_Leaders and hangs it under `puni`; null when there
// is none (0x7100a2ece4; provisional name). A character without a leader on a map with
// g_PuniFallCheckB first takes the nearest one it can see, then one of the trees it touches.
// 0x7100a2ece4
mri::Puni* Manager::takeNearest(mri::Puni* puni) {
    s32 order = puni->m_Order;
    f32 nearest = 10000.0f;
    mri::Puni* found = nullptr;
    if (puni->m_Leader == nullptr && mri::g_PuniFallCheckB) {
        for (std::list<mri::Puni*>::iterator it = m_Leaders.begin(); it != m_Leaders.end(); ++it) {
            mri::Puni* leader = *it;
            f32 distance = Distance(puni->m_Pos, leader->m_Pos);
            if (nearest > distance) {
                math::Vec3 start = puni->m_Pos + math::Vec3(0.0f, 0.1f, 0.0f);
                math::Vec3 end;
                end = start + (leader->m_Pos - puni->m_Pos + math::Vec3(0.0f, 0.1f, 0.0f));
                CollisionSegment segment;
                segment.m_Start = start;
                // FAKE: the dead first store gives m_End an old value with lane 3 cleared through the
                // integer view; the assignment after it inserts into that value, so both clears stay
                // (main's doubled `mov v1.s[3], wzr`) and `end` keeps two users, which keeps lane 3 of
                // the shared (0, 0.1, 0) constant and main's one spilled `ldr q` (docs/FAKES.md).
                segment.m_End = math::Vec3(nn::util::neon::VectorZeroW(end._v));
                segment.m_End = end;
                CollisionResult result;
                if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                    found = leader;
                    nearest = distance;
                }
            }
        }
        if (found == nullptr) {
            found = findLevel(puni, puni->m_SavedFollower);
            if (found == nullptr) {
                found = findLevel(puni, puni->m_SavedTarget);
            }
        }
    }
    if (found == nullptr) {
        for (std::list<mri::Puni*>::iterator it = m_Leaders.begin(); it != m_Leaders.end(); ++it) {
            f32 distance = Distance(puni->m_Pos, (*it)->m_Pos);
            if (nearest > distance) {
                found = *it;
                nearest = distance;
            }
        }
        if (found == nullptr) {
            return nullptr;
        }
    }
    found->m_Leader = puni;
    found->m_Order = order + 1;
    found->m_Side = puni->m_Side;
    m_Leaders.remove(found);
    return found;
}

// The first character without a leader in the tree under `other` (its m_SavedFollower and
// m_SavedTarget) that stands within 5 of the height of `puni`; null for none (0x7100a2e810;
// provisional name).
// 0x7100a2e810
mri::Puni* Manager::findLevel(mri::Puni* puni, mri::Puni* other) {
    if (other != nullptr && other->m_Leader == nullptr) {
        if (std::fabs(puni->m_Pos.get_y() - other->m_Pos.get_y()) < 5.0f) {
            return other;
        }
        if (mri::Puni* found = findLevel(puni, other->m_SavedFollower)) {
            return found;
        }
        if (mri::Puni* found = findLevel(puni, other->m_SavedTarget)) {
            return found;
        }
    }
    return nullptr;
}

// What the segment from `pos` along `dir` hits (PUNI_HIT_*, PUNI_HIT_NONE for nothing); the
// result goes to `result` (0x7100a2e764; provisional name).
// 0x7100a2e764
s32 Manager::checkHit(math::Vec3 pos, math::Vec3 dir, CollisionResult* result) {
    CollisionSegment segment;
    segment.m_Start = pos;
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((pos + dir)._v));
    if (!g_CollisionScene->checkSegment(result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        // FAKE: keeps the not-hit return in its own block (`mov w0, wzr`, not set before the tbz); no code
        // (docs/FAKES.md).
        FAKE_BARRIER();
        return mri::PUNI_HIT_NONE;
    }
    return GetHitKind(*result);
}

u32 g_FrameCount;

// FAKE: always_inline (docs/FAKES.md): main inlines every Normalize in Manager::move.
static __attribute__((always_inline)) inline void NormalizeInline(math::Vec3& v) {
    v.Normalize();
}

// checkHit as move's first tests have it inlined. `side`: one of the two side tests, whose not-hit
// kind main sets in a block of its own.
template <bool side>
static inline s32 CheckMove(math::Vec3 pos, math::Vec3 dir, CollisionResult* result) {
    CollisionSegment segment;
    segment.m_Start = pos;
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((pos + dir)._v));
    if (!g_CollisionScene->checkSegment(result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        if constexpr (side) {
            // FAKE: the annotation hides the constant until instruction selection (docs/FAKES.md); no code.
            return __builtin_annotation(mri::PUNI_HIT_NONE, "fake");
        } else {
            return mri::PUNI_HIT_NONE;
        }
    }
    return GetHitKind(*result);
}

// Moves `puni` by its velocity against the map; `mode` 0 keeps the speed, 1 and 2 also slide
// along what it hits (0x7100a2e884).
// 0x7100a2e884
void Manager::move(mri::Puni* puni, s32 mode) {
    math::Vec3 start(puni->m_Pos.get_x(), puni->m_Pos.get_y() + 1.0f, puni->m_Pos.get_z());
    math::Vec3 velocity = puni->m_Velocity;
    if (!puni->m_Dash && mode != 0) {
        f32 speed = Distance(math::Vec3::Zero(), velocity);
        if (speed > puni->m_Speed) {
            NormalizeInline(velocity);
            velocity = velocity * puni->m_Speed;
        }
        puni->m_Velocity = velocity;
    }
    math::Vec3 dir = velocity;
    NormalizeInline(dir);
    CollisionResult result;
    f32 timeScale = pouch::g_PouchData->fieldTimeStep;
    if (timeScale > 2.0f) {
        timeScale = 2.0f;
    }
    velocity._v = (velocity * timeScale)._v;
    puni->m_HitKind[0] = mri::PUNI_HIT_NONE;
    puni->m_HitKind[1] = mri::PUNI_HIT_NONE;
    if (puni->m_Rolling) {
        puni->m_Rolling = false;
        puni->m_Pos = velocity + puni->m_Pos;
        return;
    }
    if (math::Vec3(velocity.get_x(), 0.0f, velocity.get_z()).Length() < 0.1f &&
        puni->m_Mode == mri::PUNI_MODE_PARENT_MAIN) {
        // FAKE: four memory accesses for the dead store pass to count (docs/FAKES.md); no code.
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        puni->m_Velocity = math::Vec3::Zero();
        puni->m_HitKind[0] = mri::PUNI_HIT_OTHER;
        return;
    }
    if (puni->m_Mode == mri::PUNI_MODE_POINT ||
        (puni->m_Mode == mri::PUNI_MODE_ENTER && puni->m_SubMode == 2) ||
        (puni->m_Mode == mri::PUNI_MODE_EXIT && puni->m_SubMode == 1)) {
        puni->m_Pos = velocity + puni->m_Pos;
        return;
    }
    if (mri::g_PuniMoveAreaA && puni->m_Mode == mri::PUNI_MODE_MASS) {
        // FAKE: CompareNo never reads its object and main passes none.
        const pouch::GswEvent* event;
        if (event->CompareNo(as::string("STG2_22").c_str()) == 0 && puni->m_Pos.get_z() > 17.0f) {
            puni->m_Pos = velocity + puni->m_Pos;
            return;
        }
    } else if (mri::g_PuniMoveAreaB && puni->m_Mode == mri::PUNI_MODE_MASS) {
        // FAKE: CompareNo never reads its object and main passes none.
        const pouch::GswEvent* event;
        if (event->CompareNo(as::string("STG2_20").c_str()) == 0) {
            puni->m_Pos = velocity + puni->m_Pos;
            return;
        }
    }
    s32 side = g_FrameCount & 1;
    s32 checkBoth = mri::g_PuniMoveAreaB || puni->m_Mode == mri::PUNI_MODE_ESCAPE;
    s32 checkLeft = side | checkBoth;
    s32 checkRight = (side ^ 1) | checkBoth;
    math::Vec3 step = velocity;
    if (mode != 0) {
        step = dir * mri::PUNI_HANKEI + velocity;
    }
    if ((mri::g_PuniSystem->m_MapFlags & mri::PUNIGP_FLAG_BATTLEAREA) &&
        mri::g_PuniSystem->m_Attack == 3) {
        bool outside = false;
        if (mri::g_PuniTurnByCameraA) {
            outside = isOutsideQuad(puni->m_Pos, velocity, mri::s_AreaA);
        } else if (mri::g_PuniTurnByCameraB) {
            outside = isOutsideQuad(puni->m_Pos, velocity, mri::s_AreaB);
        }
        if (!outside && puni->m_HitCount < 1) {
            return;
        }
    }
    puni->m_HitKind[0] = CheckMove<false>(start, step, &result);
    if (puni->m_HitKind[0] == mri::PUNI_HIT_NONE) {
        s32 leftHit = mri::PUNI_HIT_NONE;
        if (checkLeft) {
            math::Vec3 leftHitDir = RotateEuler(dir, math::Vec3(0.0f, -45.0f, 0.0f));
            leftHit = CheckMove<true>(start + leftHitDir * mri::PUNI_HANKEI, step, &result);
        }
        s32 rightHit = mri::PUNI_HIT_NONE;
        if (checkRight) {
            math::Vec3 rightHitDir = RotateEuler(dir, math::Vec3(0.0f, 45.0f, 0.0f));
            rightHit = CheckMove<true>(start + rightHitDir * mri::PUNI_HANKEI, step, &result);
        }
        if (leftHit != mri::PUNI_HIT_NONE || rightHit != mri::PUNI_HIT_NONE) {
            puni->m_HitKind[0] = leftHit == mri::PUNI_HIT_NONE ? rightHit : leftHit;
        } else {
            puni->m_Pos = velocity + puni->m_Pos;
            return;
        }
    }
    if (mode == 0) {
        if (puni->m_HitKind[0] == mri::PUNI_HIT_FLOOR) {
            puni->m_Pos = velocity + puni->m_Pos;
        }
        return;
    }
    if ((mri::g_PuniSystem->m_MapFlags & mri::PUNIGP_FLAG_BATTLEAREA) &&
        (puni->m_Flags & mri::PUNI_FLAG_Toge) && puni->m_HitKind[0] != mri::PUNI_HIT_NONE) {
        return;
    }
    // Along the wall: the way there without the part into it, as long as the way was.
    math::Vec3 target = velocity + puni->m_Pos;
    target.set_y(puni->m_Pos.get_y());
    math::Vec3 normal = result.m_Hit.m_Normal;
    if (velocity.get_y() == 0.0f) {
        normal.set_y(0.0f);
    }
    math::Vec3 slideDir = dir - normal * dir.Dot(normal);
    f32 length = Distance(math::Vec3::Zero(), velocity);
    math::Vec3 back = -slideDir * length;
    math::Vec3 slideDelta(vsetq_lane_f32(0.0f, (puni->m_Velocity + (puni->m_Pos - (target + back)))._v, 3));
    math::Vec3 slideNorm = slideDelta;
    NormalizeInline(slideNorm);
    dir = slideNorm;
    math::Vec3 slideStep;
    slideStep = slideDelta + dir * mri::PUNI_HANKEI;
    puni->m_HitKind[1] = CheckMove<false>(start, slideStep, &result);
    if (puni->m_HitKind[1] == mri::PUNI_HIT_NONE) {
        s32 leftHit = mri::PUNI_HIT_NONE;
        if (checkLeft) {
            math::Vec3 leftHitDir = RotateEuler(dir, math::Vec3(0.0f, -45.0f, 0.0f));
            leftHit = checkHit(start + leftHitDir * mri::PUNI_HANKEI, slideStep, &result);
        }
        s32 rightHit = mri::PUNI_HIT_NONE;
        if (checkRight) {
            math::Vec3 rightHitDir = RotateEuler(dir, math::Vec3(0.0f, 45.0f, 0.0f));
            rightHit = checkHit(start + rightHitDir * mri::PUNI_HANKEI, slideStep, &result);
        }
        if (leftHit == mri::PUNI_HIT_NONE && rightHit == mri::PUNI_HIT_NONE) {
            puni->m_Pos = slideDelta + puni->m_Pos;
            puni->m_Velocity._v = vsetq_lane_f32(0.0f, slideDelta._v, 3);
            return;
        }
    }
    if (mode != 1 && mode != 2) {
        return;
    }
    // Then 45 degrees to either side of the slide.
    f32 slideLen = Distance(math::Vec3::Zero(), slideDelta);
    math::Vec3 leftDelta;
    math::Vec3 leftStep;
    {
        math::Vec3 leftRot = RotateEuler(dir, math::Vec3(0.0f, -45.0f, 0.0f));
        leftDelta = leftRot * slideLen;
        leftStep = leftRot * mri::PUNI_HANKEI + leftDelta;
    }
    s32 leftSlideHit = checkHit(start, leftStep, &result);
    if (leftSlideHit == mri::PUNI_HIT_NONE) {
        math::Vec3 leftStepNorm = leftStep;
        NormalizeInline(leftStepNorm);
        s32 leftHit = mri::PUNI_HIT_NONE;
        if (checkLeft) {
            math::Vec3 leftHitDir = RotateEuler(leftStepNorm, math::Vec3(0.0f, -45.0f, 0.0f));
            leftHit = checkHit(start + leftHitDir * mri::PUNI_HANKEI, leftStep, &result);
        }
        s32 rightHit = mri::PUNI_HIT_NONE;
        if (checkRight) {
            math::Vec3 rightHitDir = RotateEuler(leftStepNorm, math::Vec3(0.0f, 45.0f, 0.0f));
            rightHit = checkHit(start + rightHitDir * mri::PUNI_HANKEI, leftStep, &result);
        }
        leftSlideHit = (leftHit == mri::PUNI_HIT_NONE && rightHit == mri::PUNI_HIT_NONE) ? mri::PUNI_HIT_NONE
                                                                                        : mri::PUNI_HIT_OTHER;
    }
    math::Vec3 rightDelta;
    math::Vec3 rightStep;
    {
        math::Vec3 rightRot = RotateEuler(dir, math::Vec3(0.0f, 45.0f, 0.0f));
        rightDelta = rightRot * slideLen;
        rightStep = rightRot * mri::PUNI_HANKEI + rightDelta;
    }
    s32 rightSlideHit = checkHit(start, rightStep, &result);
    if (rightSlideHit == mri::PUNI_HIT_NONE) {
        math::Vec3 rightStepNorm = rightStep;
        NormalizeInline(rightStepNorm);
        s32 leftHit = mri::PUNI_HIT_NONE;
        if (checkLeft) {
            math::Vec3 leftHitDir = RotateEuler(rightStepNorm, math::Vec3(0.0f, -45.0f, 0.0f));
            leftHit = checkHit(start + leftHitDir * mri::PUNI_HANKEI, rightStep, &result);
        }
        s32 rightHit = mri::PUNI_HIT_NONE;
        if (checkRight) {
            math::Vec3 rightHitDir = RotateEuler(rightStepNorm, math::Vec3(0.0f, 45.0f, 0.0f));
            rightHit = checkHit(start + rightHitDir * mri::PUNI_HANKEI, rightStep, &result);
        }
        rightSlideHit = (leftHit == mri::PUNI_HIT_NONE && rightHit == mri::PUNI_HIT_NONE) ? mri::PUNI_HIT_NONE
                                                                                         : mri::PUNI_HIT_OTHER;
    }
    if (leftSlideHit != mri::PUNI_HIT_NONE && rightSlideHit != mri::PUNI_HIT_NONE) {
        return;
    }
    bool left;
    bool right;
    if (leftSlideHit == mri::PUNI_HIT_NONE && rightSlideHit == mri::PUNI_HIT_NONE) {
        if (puni->m_Leader == nullptr) {
            return;
        }
        // Main compares the left way's distance with itself (true but for a NaN).
        f32 distance = Distance(start + leftStep, puni->m_Leader->m_Pos);
        // FAKE: without it the test folds away.
        FAKE_VALUE_FP(distance);
        left = distance <= distance;
        right = !left;
    } else {
        left = leftSlideHit == mri::PUNI_HIT_NONE;
        right = rightSlideHit == mri::PUNI_HIT_NONE;
    }
    if (left) {
        puni->m_Pos = leftDelta + puni->m_Pos;
        puni->m_Velocity = leftDelta;
    } else if (right) {
        puni->m_Pos = rightDelta + puni->m_Pos;
        puni->m_Velocity = rightDelta;
    }
}

// Whether the point `pos` moved by `delta` stays out of the quad `quad` (four x-z corners): the
// moved point is on the outer side of one of its edges (0x7100a2f8f0; provisional name).
// 0x7100a2f8f0
bool Manager::isOutsideQuad(math::Vec3 pos, math::Vec3 delta, const math::Vec3* quad) {
    FAKE_KEEP_VECTOR(quad[1]._v);
    math::Vec3 nextPos = pos + delta;
    f32 x = pos.get_x();
    f32 z = pos.get_z();
    f32 nx = nextPos.get_x();
    {
        const math::Vec3& a = quad[0];
        const math::Vec3& b = quad[1];
        f32 before = (z - a.get_z()) * (b.get_x() - a.get_x()) - (b.get_z() - a.get_z()) * (x - a.get_x());
        f32 nz = nextPos.get_z();
        f32 after = (nz - a.get_z()) * (b.get_x() - a.get_x()) - (b.get_z() - a.get_z()) * (nx - a.get_x());
        if (before >= 0.0f && after < 0.0f) {
            return false;
        }
    }
    f32 nz = nextPos.get_z();
    for (s32 i = 1; i < 4; i++) {
        const math::Vec3& a = quad[i];
        const math::Vec3& b = quad[(i + 1) % 4];
        f32 before = (z - a.get_z()) * (b.get_x() - a.get_x()) - (x - a.get_x()) * (b.get_z() - a.get_z());
        f32 after = (nz - a.get_z()) * (b.get_x() - a.get_x()) - (nx - a.get_x()) * (b.get_z() - a.get_z());
        if (before >= 0.0f && after < 0.0f) {
            return false;
        }
    }
    return true;
}

// `v` turned by the euler angles `rot` (radians), through the quaternion of the angles
// (0x7100a2fa30; provisional name).
// 0x7100a2fa30
math::Vec3 Manager::RotateEuler(const math::Vec3& v, const math::Vec3& rot) {
    // math::Quat::FromEulerianAngle with the lanes set one at a time (as math::Vec3Static::Rotate).
    // Only cYcR, cYsR and sYcR are named: a named sinYaw * sinRoll puts a debug value between the
    // products and changes the schedule.
    f32 yaw = rot.get_z(), pitch = rot.get_y(), roll = rot.get_x();
    f64 cosYaw = std::cos(yaw * 0.5);
    f64 sinYaw = std::sin(yaw * 0.5);
    f64 cosRoll = std::cos(roll * 0.5);
    f64 sinRoll = std::sin(roll * 0.5);
    f64 cosPitch = std::cos(pitch * 0.5);
    f64 sinPitch = std::sin(pitch * 0.5);
    float32x4_t q;
    f64 cYcR = cosYaw * cosRoll;
    f32 fw = static_cast<f32>(cYcR * cosPitch + sinYaw * sinRoll * sinPitch);
    f64 cYsR = cosYaw * sinRoll;
    f64 sYcR = sinYaw * cosRoll;
    f32 fy = static_cast<f32>(cYcR * sinPitch + sinYaw * sinRoll * cosPitch);
    f32 fx = static_cast<f32>(cYsR * cosPitch - sYcR * sinPitch);
    q = vsetq_lane_f32(fx, q, 0);
    q = vsetq_lane_f32(fy, q, 1);
    q = vsetq_lane_f32(fw, q, 3);
    f32 fz = static_cast<f32>(sYcR * cosPitch - cYsR * sinPitch);
    q = vsetq_lane_f32(fz, q, 2);
    return math::Vec3(nn::util::neon::VectorRotate(v._v, q));
}

// The floor check below `start` used by fall (inlined there; segment end lane 3 cleared twice).
static inline bool CheckFall(const math::Vec3& start, const math::Vec3& end, CollisionResult& result) {
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW(end._v));
    return g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR);
}

// Drops `puni` from `pos` by its velocity onto what is below (0x7100a3061c): up to four steps of
// 0.6 to the side search both sides for a floor; Puni::m_HitKind gets what each side landed on.
// 0x7100a3061c
void Manager::fall(mri::Puni* puni, math::Vec3& pos, math::Vec3 dir, f32 distance) {
    puni->m_HitKind[0] = mri::PUNI_HIT_NONE;
    puni->m_HitKind[1] = mri::PUNI_HIT_NONE;
    if (!(puni->m_Flags & 0x1000)) {
        return;
    }
    CollisionResult result;
    for (u32 n = 5; n > 1; n--) {
        f32 step;
        math::Vec3 from(pos.get_x(), pos.get_y(), pos.get_z());
        puni->m_HitKind[0] = checkHit(from, puni->m_Velocity + math::Vec3(-0.6f, 0.0f, 0.0f), &result);
        math::Vec3 from2(pos.get_x(), pos.get_y(), pos.get_z());
        puni->m_HitKind[1] = checkHit(from2, puni->m_Velocity + math::Vec3(0.6f, 0.0f, 0.0f), &result);
        bool right = puni->m_HitKind[1] != mri::PUNI_HIT_NONE;
        s32 landed;
        if (right) {
            landed = puni->m_HitKind[1];
            if (puni->m_HitKind[0] != mri::PUNI_HIT_NONE) {
                break;
            }
        } else {
            landed = puni->m_HitKind[0];
            if (landed == mri::PUNI_HIT_NONE) {
                break;
            }
        }
        if (landed == mri::PUNI_HIT_UPDRAFT) {
            if (!mri::g_PuniFallCheckA || !(puni->m_Pos.get_y() >= -10.0f)) {
                break;
            }
            if (right) {
                if (CheckFall(pos, pos + puni->m_Velocity, result)) {
                    puni->m_HitKind[0] = GetHitKind(result);
                    break;
                }
                puni->m_HitKind[0] = mri::PUNI_HIT_NONE;
                step = -0.6f;
            } else {
                if (CheckFall(pos, pos + puni->m_Velocity, result)) {
                    puni->m_HitKind[1] = GetHitKind(result);
                    break;
                }
                puni->m_HitKind[1] = mri::PUNI_HIT_NONE;
                step = 0.6f;
            }
        } else if (!right) {
            if (mri::g_PuniFallCheckA) {
                step = 0.6f;
            } else {
                if (CheckFall(pos, pos + puni->m_Velocity, result)) {
                    puni->m_HitKind[1] = GetHitKind(result);
                    break;
                }
                puni->m_HitKind[1] = mri::PUNI_HIT_NONE;
                step = 0.6f;
            }
        } else {
            if (CheckFall(pos, pos + puni->m_Velocity, result)) {
                puni->m_HitKind[0] = GetHitKind(result);
                break;
            }
            puni->m_HitKind[0] = mri::PUNI_HIT_NONE;
            step = -0.6f;
        }
        pos.set_x(pos.get_x() + step);
        puni->m_Pos.set_x(puni->m_Pos.get_x() + step);
    }
    puni->m_Pos = puni->m_Pos + puni->m_Velocity;
    if (puni->m_HitKind[0] != mri::PUNI_HIT_NONE || puni->m_HitKind[1] != mri::PUNI_HIT_NONE) {
        puni->m_Pos.set_y(result.m_Hit.m_Pos.get_y());
    }
    if (mri::g_PuniFallCheckB && puni->m_Pos.get_z() < -1.8) {
        puni->m_Pos.set_z(-1.8f);
    }
}

// Turns `puni` to face the way it moves, slows it to its speed and moves it (0x7100a3003c). On a
// map with g_PuniTurnByCameraA or B, while Mario plays "puni_win", it faces by the camera.
// 0x7100a3003c
void Manager::turn(mri::Puni* puni) {
    f32 speed = Distance(math::Vec3::Zero(), puni->m_Velocity);
    if (speed == 0.0f) {
        return;
    }
    if (speed > 0.1f) {
        if (!mri::g_PuniTurnByCameraA && !mri::g_PuniTurnByCameraB) {
            puni->m_Dir = puni->m_Velocity.get_x() < 0.0f ? 270.0f : 90.0f;
        } else {
            player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
            player::StopWait* stop = mario->m_StopWait.get();
            if (stop->isStop() && strcmp(stop->name.c_str(), "puni_win") == 0) {
                f32 angle = math::CorrectDeg(
                    math::AngleABf(math::Vec3(0.0f, 0.0f, 0.0f),
                                   math::Vec3(puni->m_Velocity.get_x(), 0.0f, puni->m_Velocity.get_z())) -
                    wld::GetCamDir());
                puni->m_Dir = angle < 180.0f ? 90.0f : 270.0f;
            } else {
                puni->m_Dir = puni->m_Velocity.get_x() < 0.0f ? 270.0f : 90.0f;
            }
        }
    }
    if (!puni->m_Dash && speed > puni->m_Speed) {
        f32 rate = puni->m_Speed / speed;
        puni->m_Velocity = puni->m_Velocity * rate;
    }
    move(puni, 1);
    if (puni->m_HitKind[0] == mri::PUNI_HIT_NONE && puni->m_HitKind[1] == mri::PUNI_HIT_NONE) {
        puni->m_Velocity = puni->m_Velocity * 0.6f;
        puni->m_Flags &= ~0x400000;
    } else {
        puni->m_Flags |= 0x400000;
    }
}

// 0x7100a3026c
s32 Manager::checkFloor(const math::Vec3& pos, const math::Vec3& dir, math::Vec3* hit, f32 distance) {
    CollisionSegment segment;
    math::Vec3 offset;
    offset = dir * distance;
    segment.m_End = math::Vec3(pos + offset);
    // FAKE: the copy of m_End onto itself keeps main's second clear of W on the end point.
    segment.m_End = math::Vec3(segment.m_End);
    segment.m_Start = pos;
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return mri::PUNI_HIT_NONE;
    }
    *hit = result.m_Hit.m_Pos;
    if (result.m_Hit.m_Attribute & 8) {
        return mri::PUNI_HIT_FLOOR;
    }
    return static_cast<s32>(result.m_Hit.m_Attribute) >= 0 ? mri::PUNI_HIT_OTHER : mri::PUNI_HIT_UPDRAFT;
}

}  // namespace puni
}  // namespace sentai
}  // namespace fld
}  // namespace wld
