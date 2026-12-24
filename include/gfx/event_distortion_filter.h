#pragma once

// gfx::EventDistortionFilter: a screen distortion around a point that the events place. The
// parameter names come from the property set
// ("distortionFilter"), the others are invented.

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/util/util_Vector.h"

namespace gfx {

namespace cam {
class Viewproj;
}
class ColorBuffer;

/** Distorts the screen around a point, for the events. */
class EventDistortionFilter : public ScreenSpaceObj {
public:
    /** What the constant buffer holds (0x40 bytes). */
    struct Constants {
        f32 m_CenterX;      // -1 when the radius is not used
        f32 m_CenterY;
        f32 m_InnerRadius;
        f32 m_InverseRange;  // 1 / (outer - inner radius)
        f32 m_CycleU;
        f32 m_CycleV;
        f32 m_Speed;
        f32 m_Amplitude;     // times m_Intensity
        f32 m_Angle;         // in radians
        f32 m_AmplitudeBasePosZ;
        f32 m_AmplitudeMaxPosZ;
        f32 m_AmplitudeMax;  // times m_Intensity
        f32 m_ClipPosY;
        f32 m_ClipPosZ;
        f32 m_ViewportScaleX;
        f32 m_ViewportScaleY;
    };

    /**
     * Builds the three shaders ("filter"/"distortion" without and with clip_yz, "filter"/"copy"), the
     * samplers, the screen copy target and the constants.
     */
    explicit EventDistortionFilter(Manager& manager);
    ~EventDistortionFilter() override;
    /** Projects m_Center onto the screen and writes the constants. */
    void calc() override;
    /**
     * Copies the screen and draws the distortion over it while the filter is shown and the amplitude is not
     * zero.
     */
    void draw(CommandBuffer& buffer) override;
    /** Takes no events. */
    bool onEvent(s32 event, const void* arg) override;
    /**
     * Exchanges the "distortionFilter" parameters with `archive`; they are exchanged when the filter is visible or kept for an event.
     */
    void exchangeParams(ParamArchive& archive) override;

    /** Sets how often the horizontal distortion repeats, in u and v. */
    void setHorizontalDistortionCycle(f32 u, f32 v) {
        m_HorizontalDistortionCycleU = u;
        m_HorizontalDistortionCycleV = v;
    }

    u8 pad_614[0x618 - 0x614];
    cam::Viewproj* m_Viewproj;               // 0x618: the camera m_Center is projected with
    std::shared_ptr<Shader> m_Shaders[2];    // 0x620: without and with clip_yz (m_ClipsYZ picks)
    std::shared_ptr<Shader> m_CopyShader;    // 0x640
    nn::gfx::DescriptorSlot m_SamplerSlot;   // 0x650
    nn::gfx::Sampler m_Sampler;              // 0x658: the default sampler
    nn::gfx::DescriptorSlot m_LinearSamplerSlot;  // 0x6d0
    nn::gfx::Sampler m_LinearSampler;        // 0x6d8: linear filters with mipmaps
    ColorBuffer* m_ScreenCopy;               // 0x750: "full_r11g11b10"
    UniformBuffer m_Constants;               // 0x758
    u8 pad_7f8[0x800 - 0x7f8];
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
static_assert(sizeof(EventDistortionFilter) == 0x860, "EventDistortionFilter layout");
static_assert(offsetof(EventDistortionFilter, m_Viewproj) == 0x618, "EventDistortionFilter layout");
static_assert(offsetof(EventDistortionFilter, m_Center) == 0x800, "EventDistortionFilter layout");
static_assert(offsetof(EventDistortionFilter, m_Angle) == 0x83c, "EventDistortionFilter layout");
static_assert(offsetof(EventDistortionFilter, m_ClipPosZ) == 0x858, "EventDistortionFilter layout");
static_assert(sizeof(EventDistortionFilter::Constants) == 0x40, "EventDistortionFilter::Constants layout");

}  // namespace gfx
