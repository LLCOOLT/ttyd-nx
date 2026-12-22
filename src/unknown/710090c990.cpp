// The build of the hammer's swept head (wld::col::HammerSweep::init), shared by the swing's and
// the spin's hit tests (src/wld/col/hammer_hit.cpp, src/wld/fld/player/state/hammer_kaiten_swing.cpp).

#include <algorithm>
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

// 0x710090c990
void HammerSweep::init(const std::vector<math::Mtx43>& poses) {
    m_Frames.clear();
    std::vector<math::Mtx43> copies(poses);
    u64 count = copies.size();
    std::vector<math::Vec3> headPoints(count * HAMMER_HEAD_POINTS);
    std::vector<math::Vec3> edgePoints(count * HAMMER_EDGE_POINTS);
    std::vector<math::Vec3> dirs(count);

    math::Vec3 low(0.0f, 0.0f, 0.0f);
    math::Vec3 high(0.0f, 0.0f, 0.0f);

    if (count > 0) {
        const f32 stepAngle = (nn::util::FloatPi + nn::util::FloatPi) / 6.0f;
        for (u64 i = 0; i < count; i++) {
            math::Mtx43& pose = copies[i];
            f32 maxDrop = 0.0f;
            for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
                f32 s, c;
                nn::util::SinCosEst(&s, &c, stepAngle * static_cast<f32>(k));
                math::Vec3 local = (k == 6) ? math::Vec3(0.0f, 0.0f, 0.0f)
                                            : math::Vec3(s * 0.9f, c * 0.9f, 0.0f);
                math::Vec3 point = pose.get_axis_x() * local.get_x() + pose.get_axis_y() * local.get_y() +
                                   pose.get_axis_z() * local.get_z() + pose.get_axis_w();
                headPoints[i * HAMMER_HEAD_POINTS + k] = point;
                f32 drop = point.get_y() - 4.9f;
                if (maxDrop < drop) {
                    maxDrop = drop;
                }
            }

            math::Vec3 w = pose.get_axis_w();
            w.set_y(w.get_y() - maxDrop);
            pose.set_axis_w(w);

            for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
                math::Vec3& p = headPoints[i * HAMMER_HEAD_POINTS + k];
                p.set_y(p.get_y() - maxDrop);
                if (i == 0 && k == 0) {
                    low = p;
                    high = p;
                } else {
                    low = math::Vec3(std::min(low.get_x(), p.get_x()), std::min(low.get_y(), p.get_y()),
                                     std::min(low.get_z(), p.get_z()));
                    high = math::Vec3(std::max(high.get_x(), p.get_x()), std::max(high.get_y(), p.get_y()),
                                      std::max(high.get_z(), p.get_z()));
                }
            }

            edgePoints[i * HAMMER_EDGE_POINTS + 0] = pose.get_axis_y() * -2.5f + pose.get_axis_z() * -0.85f + pose.get_axis_w();
            edgePoints[i * HAMMER_EDGE_POINTS + 1] = pose.get_axis_z() * -0.85f + pose.get_axis_w();
        }

        for (u64 i = 0; i < count; i++) {
            if (i + 1 < count) {
                dirs[i] = copies[i + 1].get_axis_w() - copies[i].get_axis_w();
            } else {
                dirs[i] = math::Vec3::Zero();
            }
        }
    }

    math::Vec3 negHigh(-high.get_x(), high.get_y(), -high.get_z());
    math::Vec3 negLow(-low.get_x(), low.get_y(), -low.get_z());
    math::Vec3 boxMin(std::min({low.get_x(), negHigh.get_x(), negLow.get_x()}),
                      std::min({low.get_y(), negHigh.get_y(), negLow.get_y()}),
                      std::min({low.get_z(), negHigh.get_z(), negLow.get_z()}));
    math::Vec3 boxMax(std::max({high.get_x(), negHigh.get_x(), negLow.get_x()}),
                      std::max({high.get_y(), negHigh.get_y(), negLow.get_y()}),
                      std::max({high.get_z(), negHigh.get_z(), negLow.get_z()}));
    m_Center = (boxMin + boxMax) * 0.5f;
    math::Vec3 half = (boxMax - boxMin) * 0.5f;
    m_Extent = math::Vec3(fabsf(half.get_x()), fabsf(half.get_y()), fabsf(half.get_z()));

    m_Frames.resize(count);
    for (u64 i = 0; i < count; i++) {
        HammerSweepFrame& frame = m_Frames[i];
        *reinterpret_cast<math::Mtx43*>(&frame) = copies[i];
        for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
            frame.m_Head[k] = headPoints[i * HAMMER_HEAD_POINTS + k];
        }
        for (s32 k = 0; k < HAMMER_EDGE_POINTS; k++) {
            frame.m_Edge[k] = edgePoints[i * HAMMER_EDGE_POINTS + k];
        }
        frame.m_RestA = static_cast<f32>(i);
        frame.m_RestB = dirs[i];
        frame.m_RestC = dirs[i].Length();
    }
}

// 0x710090d92c
namespace {

// Between two samples.
HammerSweepFrame LerpFrame(const HammerSweepFrame& a, const HammerSweepFrame& b, f32 t) {
    HammerSweepFrame out;
    out.m_Pos = math::Vec3(a.m_Pos) + (math::Vec3(b.m_Pos) - math::Vec3(a.m_Pos)) * t;
    out.m_Dir = math::Vec3(a.m_Dir) + (math::Vec3(b.m_Dir) - math::Vec3(a.m_Dir)) * t;
    for (s32 k = 0; k < 2; k++) {
        out.m_Work[k] = math::Vec3(a.m_Work[k]) + (math::Vec3(b.m_Work[k]) - math::Vec3(a.m_Work[k])) * t;
    }
    // FAKE: keep the m_Head/m_Edge loads after the m_Pos/m_Dir/m_Work stores (MI scheduler would otherwise hoist ldp q17, q18, [x8, #0x40] above the sret stores).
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

// FAKE (docs/FAKES.md): a second unit that builds a DebugPad has its own (available_externally)
// copy of DebugPad's vtable, so Manager::Manager reaches the vtable through the GOT as in main.
__attribute__((used)) static void BuildDebugPad(void* storage) {
    new (storage) DebugPad();
}

// 0x710090df08
void DebugInput::read(u32* hold, f32 (*sticks)[4]) {
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
}

}  // namespace hid
