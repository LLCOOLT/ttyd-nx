// The path a partner follows (wld::fld::party::Trace).

#include "wld/fld/party/trace.h"

#include "wld/chr/chr.h"
#include "wld/fld/party/party.h"

namespace wld {
namespace fld {
namespace party {

// 0x71005787dc
Trace::Trace(u32 interval) : m_Count(0), m_Interval(interval), m_Restarted(false), m_Forced(false) {
    m_Path.clear();
    m_Free.clear();
    for (s32 i = 0; i < POINT_COUNT; i++) {
        m_Free.push_back(m_Points[i]);
    }
    m_Count = 0;
    m_Restarted = false;
}

// 0x7100578f90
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
        if (chr->isDrawn() && math::Vec3Static::XZ_DistanceSquared(pos, newest) < 0.01f) {
            return;
        }
    }
    // Too near the newest point (unless forced or the path is short).
    if (!m_Forced && !m_Path.empty() && m_Path.size() > 3 && !force) {
        math::Vec3 newest = m_Path.front().pos;
        if (chr->isDrawn() && math::Vec3Static::DistanceSquared(pos, newest) < 10.0f) {
            return;
        }
    }

    TracePoint* point;
    if (m_Path.empty()) {
        m_Restarted = true;
        if (!force) {
            point = &m_Free.front();
            m_Forced = false;
        } else {
            point = m_Free.empty() ? &m_Path.back() : &m_Free.front();
            m_Forced = true;
        }
    } else if (m_Path.size() < 4 || math::Vec3Static::DistanceSquared(chr->m_Position, party->m_Position) >= 10.0f) {
        m_Restarted = true;
        if (force) {
            point = m_Free.empty() ? &m_Path.back() : &m_Free.front();
            m_Forced = true;
        } else if (m_Path.size() < 3) {
            point = &m_Free.front();
            m_Forced = false;
        } else {
            point = m_Free.empty() ? &m_Path.back() : &m_Free.front();
        }
    } else {
        // The partner is near its target: the path starts again from here.
        m_Path.clear();
        m_Free.clear();
        for (s32 i = 0; i < POINT_COUNT; i++) {
            m_Free.push_back(m_Points[i]);
        }
        m_Count = 0;
        m_Restarted = false;
        point = &m_Free.front();
    }
    point->Unlink();
    point->pos = pos;
    if (chr->isDrawn()) {
        point->mode = 0;
    } else {
        point->mode = chr->isCulled() ? 2 : 1;
    }
    m_Path.push_front(*point);
}

// 0x7100579414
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
