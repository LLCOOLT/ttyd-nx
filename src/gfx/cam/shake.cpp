// gfx::cam::Shake. Its constructor is in a unit of its own: Viewproj's constructor inlines it at
// link time, after operator new has been inlined, and so reloads Viewproj::m_View after the
// stores to the new object (a constructor in viewproj.cpp is inlined before, and the reload
// goes).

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
