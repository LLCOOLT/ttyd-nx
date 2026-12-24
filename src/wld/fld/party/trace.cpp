// The path a partner follows (wld::fld::party::Trace).

#include "wld/fld/party/trace.h"

#include "wld/chr/chr.h"
#include "wld/fld/party/party.h"

namespace wld {
namespace fld {
namespace party {

namespace {
/** How many points the list has. */
s32 Length(const Trace::PointList& list) {
    s32 n = 0;
    for (Trace::PointList::const_iterator it = list.begin(); it != list.end(); ++it) {
        n++;
    }
    return n;
}

/** Empties the way: all points are free again. */
void Reset(Trace* trace) {
    trace->m_Path.clear();
    trace->m_Free.clear();
    for (s32 i = 0; i < Trace::POINT_COUNT; i++) {
        trace->m_Free.push_back(trace->m_Points[i]);
    }
    trace->m_Count = 0;
    trace->m_Restarted = false;
}
}  // namespace

Trace::Trace(u32 interval) : m_Count(0), m_Interval(interval), m_Restarted(false), m_Forced(false) {
    m_Path.clear();
    m_Free.clear();
    for (s32 i = 0; i < POINT_COUNT; i++) {
        m_Free.push_back(m_Points[i]);
    }
    m_Count = 0;
    m_Restarted = false;
}

void Trace::add(chr::Chr* chr, Party* party, bool force) {
    math::Vec3 pos = chr->m_Position;
    m_Restarted = false;
    if (++m_Count < m_Interval) {
        return;
    }
    m_Count = 0;
    // Not moved since the newest point (its height aside).
    if (!m_Path.empty()) {
        math::Vec3 newest = m_Path.front().pos;
        if (chr->isDrawn()) {
            newest.set_y(pos.get_y());
            if (math::Vec3Static::DistanceSquared(pos, newest) < 0.01f) {
                return;
            }
        }
    }
    // Too near the newest point (unless forced or the path is short).
    if (!m_Forced && !m_Path.empty() && Length(m_Path) > 4 && !force) {
        math::Vec3 newest = m_Path.front().pos;
        if (chr->isDrawn() && math::Vec3Static::DistanceSquared(pos, newest) < 10.0f) {
            return;
        }
    }

    // Moves the point at `it` to the front of the path at the character's position.
    // The path as a reference: push_front then uses the root address the list tests already hold.
    PointList& path = m_Path;
    auto push = [&](PointList::iterator it) {
        TracePoint& point = *it;
        it.GetNode()->Unlink();
        point.pos._v = pos._v;
        if (chr->isDrawn()) {
            point.mode = TracePoint::MODE_DRAWN;
        } else if (chr->isFalling()) {
            point.mode = TracePoint::MODE_FALL;
        } else {
            point.mode = TracePoint::MODE_JUMP;
        }
        path.push_front(point);
    };
    if (Length(m_Path) >= 5 &&
        math::Vec3Static::DistanceSquared(chr->m_Position, party->m_Position) < 10.0f) {
        // The partner is near its target: the path starts again from here.
        Reset(this);
    } else {
        m_Restarted = true;
        if (force) {
            if (m_Free.empty()) {
                push(--m_Path.end());
            } else {
                push(m_Free.begin());
            }
            m_Forced = true;
            return;
        }
        if (Length(m_Path) < 4) {
            push(m_Free.begin());
            m_Forced = false;
            return;
        }
        if (m_Free.empty()) {
            push(--m_Path.end());
        } else {
            push(m_Free.begin());
        }
        return;
    }
    push(m_Free.begin());
}

void Trace::pop() {
    if (m_Path.empty()) {
        return;
    }
    TracePoint& point = m_Path.back();
    point.Unlink();
    m_Free.push_front(point);
}

}  // namespace party
}  // namespace fld
}  // namespace wld
