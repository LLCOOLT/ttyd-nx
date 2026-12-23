// gfx::cam::Shake: the shake of the camera's view. Its constructor has a file of its own, which decides when
// it is inlined into Viewproj's.

#include "gfx/cam/viewproj.h"

namespace gfx {
namespace cam {

Shake::Shake() {
    m_Paused = false;
    m_Blurring = false;
    for (s32 i = 0; i < 4; i++) {
        Channel& channel = m_Channels[i];
        channel.m_Type = TYPE_DEFAULT;
        channel.m_Count = -1.0f;
        channel.m_Frames = 0.0f;
        channel.m_Width = 0.0f;
        channel.m_Height = 0.0f;
        channel.m_Phase = 0.0f;
    }
    m_Time = 0.0f;
    m_Offset = math::Vec3();
    m_Mode = MODE_DEFAULT;
}

}  // namespace cam
}  // namespace gfx
