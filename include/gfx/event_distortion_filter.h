#pragma once

// gfx::EventDistortionFilter (RTTI name): a screen distortion around a point that the events
// place. Only the parameters are decompiled so far; their names come from the property set
// ("distortionFilter"), the others are invented (NAME_PROVENANCE.md).

#include "gfx/screen_space_obj.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class EventDistortionFilter : public ScreenSpaceObj {
public:
    // The "distortionFilter" parameters (0x71009671a4); they are exchanged when the filter is
    // visible or kept for an event.
    void exchangeParams(ParamArchive& archive) override;

    void setHorizontalDistortionCycle(f32 u, f32 v) {
        m_HorizontalDistortionCycleU = u;
        m_HorizontalDistortionCycleV = v;
    }

    u8 pad_614[0x800 - 0x614];
    nn::util::Vector3fType m_Center;        // 0x800: in the world (calc projects it)
    nn::util::Vector3fType m_ScreenCenter;  // 0x810
    f32 m_InnerRadius;                      // 0x820
    f32 m_OuterRadius;                      // 0x824
    f32 m_Amplitude;                        // 0x828
    f32 m_Intensity;                        // 0x82c: set by the SetDistortionIntesity native
    f32 m_HorizontalDistortionCycleU;       // 0x830
    f32 m_HorizontalDistortionCycleV;       // 0x834
    f32 m_Speed;                            // 0x838
    s32 m_Angle;                            // 0x83c
    bool m_IgnoresRadius;                   // 0x840: "ignoreRadiusEnable"
    bool m_SavesForEvent;                   // 0x841: "saveForEvent"
    f32 m_AmplitudeBasePosZ;                // 0x844
    f32 m_AmplitudeMaxPosZ;                 // 0x848
    f32 m_AmplitudeMax;                     // 0x84c
    bool m_ClipsYZ;                         // 0x850: "clipYZ"
    f32 m_ClipPosY;                         // 0x854
    f32 m_ClipPosZ;                         // 0x858
};

}  // namespace gfx
