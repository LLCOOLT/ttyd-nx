// The build of the hammer's swept head (wld::col::HammerSweep::init), shared by the swing's and
// the spin's hit tests (src/wld/col/hammer_hit.cpp, src/wld/fld/player/state/hammer_kaiten_swing.cpp).

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "fake.h"
#include "hid/base_pad.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"
#include "wld/col/hammer_hit.h"

namespace wld {
namespace col {

/**
 * Places the seven points of the head's ring and the two of its edge at every pose, lowers the poses whose head
 * goes over 4.9, and takes the box around the whole path, turned about the character too.
 */
void HammerSweep::init(const std::vector<math::Mtx43>& poses) {
    math::Vec3 high(0.0f, 0.0f, 0.0f);
    m_Frames.clear();
    u64 count = poses.size();
    std::vector<math::Mtx43> copies(count);
    {
        std::vector<std::array<math::Vec3, HAMMER_HEAD_POINTS>> headPoints(count);
        std::vector<std::array<math::Vec3, HAMMER_EDGE_POINTS>> edgePoints(count);
        std::vector<math::Vec3> dirs(count);
        for (u64 i = 0; i < count; i++) {
            copies[i] = poses[i];
        }

        math::Vec3 low(0.0f, 0.0f, 0.0f);
        bool inited = false;
        // FAKE: the two temporaries of `high`: main picks x and y between two loaded vectors, and only z by address.
        auto extend = [&](const math::Vec3& p) {
            if (!inited) {
                inited = true;
                // FAKE: set_z written out: main builds `low` from the lowered point and `high` from the loaded one.
                low.set_x(p.get_x());
                low.set_y(p.get_y());
                low._v = vsetq_lane_f32(p.get_z(), low._v, 2);
                low._v = vsetq_lane_f32(0.0f, low._v, 3);
                high = p;
            } else {
                low.set_x((low.get_x() > p.get_x() ? p : low).get_x());
                low.set_y((low.get_y() > p.get_y() ? p : low).get_y());
                low.set_z((low.get_z() > p.get_z() ? p : low).get_z());
                high.set_x((high.get_x() < p.get_x() ? math::Vec3(p) : high).get_x());
                high.set_y((high.get_y() < p.get_y() ? math::Vec3(p) : high).get_y());
                high.set_z((high.get_z() < p.get_z() ? p : high).get_z());
            }
        };

        const f32 stepAngle = (nn::util::FloatPi + nn::util::FloatPi) / 6.0f;
        for (u64 i = 0; i < count; i++) {
            math::Mtx43& pose = copies[i];
            f32 maxDrop = 0.0f;
            for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
                f32 angle = stepAngle * static_cast<f32>(k);
                math::Vec3 ring = math::Vec3(-nn::util::SinEst(angle), nn::util::CosEst(angle), 0.0f) * 0.9f;
                // The last point is the centre.
                math::Vec3 local(k == 6 ? nn::util::neon::VectorZero() : ring._v);
                math::Vec3 point = pose.Transform(local);
                headPoints[i][k] = point;
                f32 drop = point.get_y() - 4.9f;
                if (maxDrop < drop) {
                    maxDrop = drop;
                }
            }

            math::Vec3 w = pose.get_axis_w();
            // FAKE: keeps the store of the whole vector (main); without it VectorCombine stores y alone.
            FAKE_BARRIER();
            w.set_y(w.get_y() - maxDrop);
            pose.set_axis_w(w);

            for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
                math::Vec3& p = headPoints[i][k];
                p.set_y(p.get_y() - maxDrop);
                extend(p);
            }

            edgePoints[i][0] = pose.Transform(math::Vec3(0.0f, -2.5f, -0.85f));
            edgePoints[i][1] = pose.Transform(math::Vec3(0.0f, 0.0f, -0.85f));
        }

        for (u64 i = 0; i < count; i++) {
            if (count - 1 > i) {
                dirs[i] = copies[i + 1].get_axis_w() - copies[i].get_axis_w();
            } else {
                dirs[i] = math::Vec3::Zero();
            }
        }

        // The box turned by half a turn and by a quarter both ways.
        math::Vec3 lo = low;
        math::Vec3 hi = high;
        extend(math::Vec3(-lo.get_x(), lo.get_y(), -lo.get_z()));
        extend(math::Vec3(-hi.get_x(), hi.get_y(), -hi.get_z()));
        extend(math::Vec3(lo.get_z(), lo.get_y(), lo.get_x()));
        extend(math::Vec3(hi.get_z(), hi.get_y(), hi.get_x()));
        extend(math::Vec3(-lo.get_z(), lo.get_y(), -lo.get_x()));
        extend(math::Vec3(-hi.get_z(), hi.get_y(), -hi.get_x()));
        m_Center = (low + high) * 0.5f;
        m_Extent = (high - low) / 2.0f;

        m_Frames.resize(count);
        for (u64 i = 0; i < count; i++) {
            *reinterpret_cast<math::Mtx43*>(&m_Frames[i]) = copies[i];
            std::copy(headPoints[i].begin(), headPoints[i].end(), m_Frames[i].m_Head);
            std::copy(edgePoints[i].begin(), edgePoints[i].end(), m_Frames[i].m_Edge);
            m_Frames[i].m_RestA = static_cast<f32>(i);
            m_Frames[i].m_RestC = dirs[i].Length();
            m_Frames[i].m_RestB = dirs[i];
        }
    }
    // FAKE: `high` outlives the block and the barrier keeps the end of the function one block in the unit's own
    // compile, so main's last store of `high` (dead) stays.
    FAKE_BARRIER();
}

namespace {

/** Between two samples. */
HammerSweepFrame LerpFrame(const HammerSweepFrame& a, const HammerSweepFrame& b, f32 t) {
    HammerSweepFrame out;
    out.m_Pos = math::Vec3(a.m_Pos) + (math::Vec3(b.m_Pos) - math::Vec3(a.m_Pos)) * t;
    out.m_Dir = math::Vec3(a.m_Dir) + (math::Vec3(b.m_Dir) - math::Vec3(a.m_Dir)) * t;
    for (s32 k = 0; k < 2; k++) {
        out.m_Work[k] = math::Vec3(a.m_Work[k]) + (math::Vec3(b.m_Work[k]) - math::Vec3(a.m_Work[k])) * t;
    }
    // FAKE: keep the m_Head/m_Edge loads after the m_Pos/m_Dir/m_Work stores (MI scheduler would otherwise
    // hoist ldp q17, q18, [x8, #0x40] above the sret stores).
    FAKE_BARRIER();
    for (s32 k = 0; k < 5; k++) {
        out.m_Head[k] = math::Vec3(a.m_Head[k]) + (math::Vec3(b.m_Head[k]) - math::Vec3(a.m_Head[k])) * t;
    }
    // FAKE: the last two head points and the edge are read from both frames before the first of the four is stored
    // (main's order of the edge's loads).
    math::Vec3 headA5 = a.m_Head[5];
    math::Vec3 headB5 = b.m_Head[5];
    math::Vec3 headA6 = a.m_Head[6];
    math::Vec3 headB6 = b.m_Head[6];
    math::Vec3 edgeA0 = a.m_Edge[0];
    math::Vec3 edgeB0 = b.m_Edge[0];
    math::Vec3 edgeA1 = a.m_Edge[1];
    math::Vec3 edgeB1 = b.m_Edge[1];
    out.m_Head[5] = headA5 + (headB5 - headA5) * t;
    out.m_Head[6] = headA6 + (headB6 - headA6) * t;
    out.m_Edge[0] = edgeA0 + (edgeB0 - edgeA0) * t;
    out.m_Edge[1] = edgeA1 + (edgeB1 - edgeA1) * t;
    out.m_RestC = a.m_RestC + (b.m_RestC - a.m_RestC) * t;
    out.m_RestA = a.m_RestA + t * (b.m_RestA - a.m_RestA);
    return out;
}

}  // namespace

/** The frame at `frame`, between two samples interpolated (the name is invented). */
HammerSweepFrame HammerSweep::getFrame(f32 frame) const {
    f32 last = static_cast<f32>(m_Frames.size() - 1);
    f32 clamped = std::fmin(std::fmax(frame, 0.0f), last);
    f32 whole;
    f32 t = std::modf(clamped, &whole);
    s32 index = static_cast<s32>(whole);
    if (t == 0.0f && static_cast<u64>(index) < m_Frames.size()) {
        return m_Frames[index];
    }
    return LerpFrame(m_Frames[index], m_Frames[index + 1], t);
}

}  // namespace col
}  // namespace wld

namespace hid {

// FAKE: a second unit that builds a DebugPad has its own (available_externally) copy of DebugPad's
// vtable, so Manager::Manager reaches the vtable through the GOT as in main.
__attribute__((used)) static void BuildDebugPad(void* storage) {
    new (storage) DebugPad();
}

/** Clears the buttons and the sticks. */
void DebugInput::read(u32* hold, f32 (*sticks)[4]) {
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
}

}  // namespace hid
