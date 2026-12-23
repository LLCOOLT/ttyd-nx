#pragma once

// The path a partner follows (wld::fld::party::Trace, the object at Party + 0x13f0; 0x102c
// bytes): up to 64 points (RTTI wld::fld::party::Trace::TracePoint) where its target was, the
// newest at the front of m_Path.
//
// FIXME: party.h maps the same object member by member (FollowPoint, m_FollowFree, m_FollowPath,
// m_FollowPoints, m_FollowPointCount, m_FollowPathFull); Party should hold a Trace instead.

#include <array>

#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr
namespace fld {
namespace party {

class Party;

class Trace {
public:
    class TracePoint : public nn::util::IntrusiveListBaseNode<TracePoint> {
    public:
        TracePoint() : mode(0) {}
        virtual ~TracePoint() {}

        u8 pad_18[0x20 - 0x18];
        math::Vec3 pos;  // 0x20
        // 0 when the target was drawn there, 1 when not drawn, 2 when culled.
        s32 mode;        // 0x30
    };
    typedef nn::util::IntrusiveList<TracePoint, nn::util::IntrusiveListBaseNodeTraits<TracePoint>> PointList;
    static const s32 POINT_COUNT = 64;

    // The points all free; one is taken every `interval` updates (0x71005787dc).
    explicit Trace(u32 interval);
    // Takes the position of `chr`, the target of `party`, every m_Interval calls (0x7100578f90):
    // none when it has not moved, and the path restarts once `party` is far from it. `force`
    // takes it even when near the last point.
    void add(chr::Chr* chr, Party* party, bool force);
    // Hands the oldest point back (0x7100579414; Party::updateVisibility, after it heads there).
    void pop();

    PointList m_Free;  // 0x0
    PointList m_Path;  // 0x10
    std::array<TracePoint, POINT_COUNT> m_Points;  // 0x20
    u32 m_Count;     // 0x1020: calls since the last point
    u32 m_Interval;  // 0x1024
    bool m_Restarted;  // 0x1028: the last add started the path again
    bool m_Forced;     // 0x1029: the newest point was a forced one
};
static_assert(sizeof(Trace) == 0x1030, "Trace layout");
static_assert(offsetof(Trace, m_Forced) == 0x1029, "Trace layout");
static_assert(sizeof(Trace::TracePoint) == 0x40, "Trace::TracePoint layout");
static_assert(offsetof(Trace::TracePoint, pos) == 0x20, "Trace::TracePoint layout");
static_assert(offsetof(Trace::TracePoint, mode) == 0x30, "Trace::TracePoint layout");

}  // namespace party
}  // namespace fld
}  // namespace wld
