// The build of the hammer's swept head (wld::col::HammerSweep::init), shared by the swing's and
// the spin's hit tests (src/wld/col/hammer_hit.cpp, src/wld/fld/player/state/hammer_kaiten_swing.cpp).

#include <algorithm>
#include <vector>

#include "hid/base_pad.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "wld/col/hammer_hit.h"

namespace wld {
namespace col {

// 0x710090c990
// Draft of the structure: main copies the poses, places the head's seven points (the corners and
// centre of its face, 0.9 of its size) and the two of its edge with each pose, keeps the box
// around them all, and enters one frame per pose.
// TODO: the head's points are written from the shape of the loop only; their offsets and the
// work vectors (m_Work) are not traced yet.
void HammerSweep::init(const std::vector<math::Mtx43>& poses) {
    m_Frames.clear();
    std::vector<math::Mtx43> copies(poses);
    std::vector<HammerSweepFrame> frames(copies.size());
    math::Vec3 low(__FLT_MAX__, __FLT_MAX__, __FLT_MAX__);
    math::Vec3 high(-__FLT_MAX__, -__FLT_MAX__, -__FLT_MAX__);
    for (u64 i = 0; i < copies.size(); i++) {
        const math::Mtx43& pose = copies[i];
        HammerSweepFrame& frame = frames[i];
        frame.m_Pos = pose.get_axis_w();
        frame.m_Dir = pose.get_axis_z();
        #pragma clang loop unroll(full)
        for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
            // TODO: the point's place on the head's face.
            math::Vec3 point = math::Vec3Static::Transform(math::Vec3::Zero(), pose) * 0.9f;
            frame.m_Head[k] = point;
            low = math::Vec3(std::min(low.get_x(), point.get_x()), std::min(low.get_y(), point.get_y()),
                             std::min(low.get_z(), point.get_z()));
            high = math::Vec3(std::max(high.get_x(), point.get_x()), std::max(high.get_y(), point.get_y()),
                              std::max(high.get_z(), point.get_z()));
        }
        #pragma clang loop unroll(full)
        for (s32 k = 0; k < HAMMER_EDGE_POINTS; k++) {
            frame.m_Edge[k] = pose.get_axis_w();
        }
    }
    for (u64 i = 0; i < frames.size(); i++) {
        m_Frames.push_back(frames[i]);
    }
    m_Center = (low + high) * 0.5f;
    m_Extent = (high - low) * 0.5f;
}

}  // namespace col
}  // namespace wld

namespace hid {

// 0x710090df08
void DebugInput::read(u32* hold, f32 (*sticks)[4]) {
    *hold = 0;
    (*sticks)[0] = 0.0f;
    (*sticks)[1] = 0.0f;
    (*sticks)[2] = 0.0f;
    (*sticks)[3] = 0.0f;
}

}  // namespace hid
