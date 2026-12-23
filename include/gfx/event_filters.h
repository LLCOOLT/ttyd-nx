#pragma once

// Screen filters the event scripts switch on and drive through the gfx natives (RTTI names:
// gfx::EventRadialBlurFilter and gfx::EventMonitorFilter derive from gfx::ScreenSpaceObj;
// gfx::GlowFilter from gfx::ScreenSpaceObj and, privately, gfx::UtilMixin). Only the members the
// natives set are mapped; their names follow the natives (NAME_PROVENANCE.md).

#include <array>
#include <memory>
#include <vector>

#include "gfx/element.h"
#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

// A radial blur around a point of the screen.
class EventRadialBlurFilter : public ScreenSpaceObj {
public:
    // The shader's constants (names invented).
    struct Params {
        f32 m_CenterX;   // 0x00
        f32 m_CenterY;   // 0x04
        f32 m_Radius;    // 0x08
        f32 m_Alpha;     // 0x0c
        s32 m_Sampling;  // 0x10
    };

    // Loads the shaders, makes the sampler and the blend state and takes the manager's
    // "full_r11g11b10" target (0x71009493dc).
    explicit EventRadialBlurFilter(Manager& manager);
    ~EventRadialBlurFilter() override;  // 0x710094974c
    // Writes the parameters to the constants (0x71009498ac).
    void calc() override;
    // Blurs the screen towards the centre and copies it back (0x7100949964).
    void draw(CommandBuffer& buffer) override;
    // Event 1 resets the parameters and hides the filter (0x7100949da4).
    bool onEvent(s32 event, const void* arg) override;
    // Hides the filter when reading; nothing is exchanged (0x7100949de8).
    void exchangeParams(ParamArchive& archive) override;

    // The parameters' defaults (inlined into onEvent).
    void resetParams() {
        m_CenterX = 0.5f;
        m_CenterY = 0.5f;
        m_Alpha = 0.8f;
        m_Radius = 0.3f;
        m_Sampling = 8;
    }

    void setCenter(f32 x, f32 y) {
        m_CenterX = x;
        m_CenterY = y;
    }

    u8 pad_614[0x618 - 0x614];
    void* unk_618;                          // 0x618
    std::shared_ptr<Shader> m_Shader;       // 0x620: "filter"/"event_radialblur"
    std::shared_ptr<Shader> m_CopyShader;   // 0x630: "filter"/"copy"
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x640
    nn::gfx::Sampler m_Sampler;             // 0x648
    nn::gfx::BlendState m_Blend;            // 0x6c0
    ColorBuffer* m_Target;                  // 0x6e8: the manager's "full_r11g11b10"
    UniformBuffer m_UniformBuffer;          // 0x6f0
    f32 m_CenterX;   // 0x790: in screen coordinates, 0 to 1
    f32 m_CenterY;   // 0x794
    f32 m_Alpha;     // 0x798
    f32 m_Radius;    // 0x79c
    s32 m_Sampling;  // 0x7a0
};
static_assert(sizeof(EventRadialBlurFilter) == 0x7b0, "EventRadialBlurFilter layout");
static_assert(offsetof(EventRadialBlurFilter, m_Shader) == 0x620, "EventRadialBlurFilter layout");
static_assert(offsetof(EventRadialBlurFilter, m_Target) == 0x6e8, "EventRadialBlurFilter layout");
static_assert(offsetof(EventRadialBlurFilter, m_Sampling) == 0x7a0, "EventRadialBlurFilter layout");
static_assert(sizeof(EventRadialBlurFilter::Params) == 0x14, "EventRadialBlurFilter::Params layout");
static_assert(offsetof(EventRadialBlurFilter::Params, m_Sampling) == 0x10, "EventRadialBlurFilter::Params layout");

// The "monitor" look of event scenes (a picture on an old screen): its effects are switched on
// one by one, each with its strength.
class EventMonitorFilter : public ScreenSpaceObj {
public:
    void setCromaticAberration(f32 ur, f32 vr, f32 ub, f32 vb) {
        m_CromaticAberrationUR = ur;
        m_CromaticAberrationVR = vr;
        m_CromaticAberrationUB = ub;
        m_CromaticAberrationVB = vb;
    }
    // Switching the motion blur on starts it without the previous frames.
    void setMotionBlurEnabled(bool enable) {
        if (!m_EnablesMotionBlur && enable) {
            m_HasMotionBlurHistory = false;
        }
        m_EnablesMotionBlur = enable;
    }

    // The constant buffer of the shader (0x44 bytes): each effect's values, or the neutral ones
    // while the effect is off.
    struct Params {
        f32 m_CromaticAberration[4];  // 0x00: UR, VR, UB, VB
        f32 m_MotionBlurAlpha;        // 0x10
        f32 m_SaturationScale;        // 0x14
        f32 m_ValueScale;             // 0x18
        f32 m_Scanline[3];            // 0x1c: alpha, count, speed
        f32 m_NoiseAlpha;             // 0x28
        f32 m_ColorbarAlpha;          // 0x2c
        f32 m_ScrollSpeed;            // 0x30
        f32 m_ScrollTime;             // 0x34
        f32 m_ScrollThreshold;        // 0x38
        f32 m_CurveRate;              // 0x3c
        f32 m_ScrollElapsed;          // 0x40
    };

    explicit EventMonitorFilter(Manager& manager);  // 0x7100947170
    ~EventMonitorFilter() override;                 // 0x71009477dc

    // Follows the screen size and writes the constant buffer (0x71009479f0).
    void calc() override;
    void draw(CommandBuffer& buffer) override;          // 0x7100947bf0
    bool onEvent(s32 event, const void* arg) override;  // 0x7100948b40
    // Resets the parameters and hides the filter when reading; nothing is exchanged
    // (0x7100948b48).
    void exchangeParams(ParamArchive& archive) override;

    // Marks the stencil where the scene's elements of shader type 13 are, with its camera; false when
    // none is picked (inlined into draw).
    bool _drawStencil(CommandBuffer& buffer);

    // The parameters' defaults (inlined into the constructor and exchangeParams).
    void resetParams() {
        m_EnablesCromaticAberration = false;
        m_CromaticAberrationUR = 0.0012f;
        m_CromaticAberrationVR = 0.0012f;
        m_CromaticAberrationUB = 0.0f;
        m_CromaticAberrationVB = 0.0f;
        m_EnablesSaturation = true;
        m_SaturationScale = 1.25f;
        m_EnablesValue = true;
        m_ValueScale = 0.9f;
        m_EnablesMotionBlur = false;
        m_MotionBlurAlpha = 0.8f;
        m_EnablesScanline = true;
        m_ScanlineAlpha = 0.025f;
        m_ScanlineCount = 1000.0f;
        m_ScanlineSpeed = 0.4f;
        m_EnablesNoise = true;
        m_NoiseAlpha = -0.05f;
        m_EnablesColorbar = false;
        m_ColorbarAlpha = 1.0f;
        m_EnablesScroll = false;
        m_ScrollSpeed = 2.5f;
        m_ScrollThreshold = 0.8f;
        m_ScrollTime = 5.0f;
        m_EnablesCurve = true;
        m_CurveRate = 0.025f;
        m_ScrollElapsed = 0.0f;
    }

    SceneObj* m_Scene = nullptr;            // 0x618: the scene whose elements mark the stencil
    void* m_StencilSource = nullptr;        // 0x620
    std::shared_ptr<Shader> m_Shader;       // 0x628: "filter"/"event_monitor"
    std::shared_ptr<Shader> m_CopyShader;   // 0x638: "filter"/"copy"
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x648
    nn::gfx::Sampler m_Sampler;             // 0x650: repeating
    ColorBuffer* m_Source;                  // 0x6c8: the colour buffer the filter reads
    UniformBuffer m_UniformBuffer;          // 0x6d0
    ColorBuffer* m_Capture;                 // 0x770: the manager's "capture_r10g10b10a2"
    std::unique_ptr<Texture> m_History;     // 0x778
    nn::gfx::Sampler m_HistorySampler;      // 0x780
    nn::gfx::DescriptorSlot m_HistorySamplerSlot;  // 0x7f8
    nn::gfx::DescriptorSlot m_HistorySlot;         // 0x800
    void* pad_808 = nullptr;                // 0x808: zeroed, not read by the decompiled functions
    bool m_HasMotionBlurHistory;          // 0x810: cleared when the motion blur is switched on
    bool m_IsHdrPass = false;             // 0x811
    u8 pad_812[0x814 - 0x812];
    bool m_EnablesCromaticAberration;     // 0x814
    f32 m_CromaticAberrationUR;           // 0x818
    f32 m_CromaticAberrationVR;           // 0x81c
    f32 m_CromaticAberrationUB;           // 0x820
    f32 m_CromaticAberrationVB;           // 0x824
    bool m_EnablesSaturation;             // 0x828
    f32 m_SaturationScale;                // 0x82c
    bool m_EnablesValue;                  // 0x830
    f32 m_ValueScale;                     // 0x834
    bool m_EnablesMotionBlur;             // 0x838
    f32 m_MotionBlurAlpha;                // 0x83c
    bool m_EnablesScanline;               // 0x840
    f32 m_ScanlineAlpha;                  // 0x844
    f32 m_ScanlineCount;                  // 0x848
    f32 m_ScanlineSpeed;                  // 0x84c
    bool m_EnablesNoise;                  // 0x850
    f32 m_NoiseAlpha;                     // 0x854
    bool m_EnablesColorbar;               // 0x858
    f32 m_ColorbarAlpha;                  // 0x85c
    bool m_EnablesScroll;                 // 0x860
    f32 m_ScrollSpeed;                    // 0x864
    f32 m_ScrollThreshold;                // 0x868
    f32 m_ScrollTime;                     // 0x86c
    bool m_EnablesCurve;                  // 0x870
    f32 m_CurveRate;                      // 0x874
    f32 m_ScrollElapsed;                  // 0x878: seconds, wrapped at a day
    u8 pad_87c[0x880 - 0x87c];
    nn::gfx::BlendState m_CopyBlend;            // 0x880
    nn::gfx::DepthStencilState m_StencilWrite;  // 0x8a8: stencil 1 where the depth test passes
    nn::gfx::DepthStencilState m_StencilTest;   // 0x8c4: draws where the stencil is not 1
    nn::gfx::DepthStencilState m_StencilClear;  // 0x8e0: clears the stencil bit
};
static_assert(sizeof(EventMonitorFilter) == 0x900, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_Scene) == 0x618, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_Capture) == 0x770, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_CromaticAberrationUB) == 0x820, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_ScanlineAlpha) == 0x844, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_ScrollThreshold) == 0x868, "EventMonitorFilter layout");
static_assert(offsetof(EventMonitorFilter, m_StencilClear) == 0x8e0, "EventMonitorFilter layout");
static_assert(sizeof(EventMonitorFilter::Params) == 0x44, "EventMonitorFilter::Params layout");
static_assert(offsetof(EventMonitorFilter::Params, m_NoiseAlpha) == 0x28, "EventMonitorFilter::Params layout");
static_assert(offsetof(EventMonitorFilter::Params, m_ScrollElapsed) == 0x40, "EventMonitorFilter::Params layout");

// A glow around the bright parts of the screen: the bloom shader's passes blur the screen at
// four sizes, and two scenes' models mask where the glow is applied.
class GlowFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // The constant buffer of the glow shader (only the values the constructor writes are mapped).
    struct Params {
        Params() : m_Threshold{3.5f, 1.0f, 3.5f, 1.0f}, m_Blend{0.2f, 1.0f} {}

        nn::util::Float4 m_Threshold;  // 0x00: as gfx::post::Bloom's; calc writes the power (y)
        nn::util::Float2 m_Blend;      // 0x10: the blend factor, 1
        u8 pad_18[0x28 - 0x18];
    };
    // The constant buffer of one blur pass: a 9-tap Gaussian (the outer weights first, the
    // centre weight twice) and the step between the taps.
    struct BlurParams {
        f32 m_Weights[6];   // 0x00
        f32 m_TexelStep[2];  // 0x18
    };

    explicit GlowFilter(Manager& manager);  // 0x71009f3f58
    ~GlowFilter() override;                 // 0x71009f4fc0

    void calc() override;                                // 0x71009f5684
    void draw(CommandBuffer& buffer) override;           // 0x71009f5ac8
    bool onEvent(s32 event, const void* arg) override;   // 0x71009f6c14
    // Exchanges nothing (0x71009f70fc).
    void exchangeParams(ParamArchive& archive) override;

    // Draws the masking models into the stencil (inlined into draw).
    void _applyStencilMask(CommandBuffer& buffer);
    // Draws the glow source, the frame's colour under the mask, into the HDR buffer (inlined into
    // draw; the name is invented).
    void _drawGlowSource(CommandBuffer& buffer);

    std::array<std::shared_ptr<Shader>, 10> m_BloomShaders;  // 0x630: "shader_pass" 0 to 9
    std::shared_ptr<Shader> m_CopyShader;        // 0x6d0
    std::shared_ptr<Shader> m_GlowShader;        // 0x6e0
    UniformBuffer m_ParamBuffer;                 // 0x6f0: Params
    // BlurParams of each size, horizontal then vertical.
    std::array<std::array<UniformBuffer, 2>, 4> m_BlurBuffers;  // 0x790
    ColorBuffer* m_HdrBuffer;                    // 0xc90: "full_r11g11b10"
    ColorBuffer* m_LdrBuffer;                    // 0xc98: "full_r8g8b8a8"
    util::Sampler m_LinearSampler;               // 0xca0
    util::TextureSet m_BlurTargets[4];           // 0xd20: 800x450 down to 100x56
    util::TextureSet m_BlurWorkTargets[4];       // 0xf80: the same sizes
    nn::gfx::BlendState m_GlowBlend;             // 0x11e0: blend mode 11
    nn::gfx::BlendState m_CopyBlend;             // 0x1208: blend mode 2
    bool m_MasksScene = true;                    // 0x1230: m_Scene's models mask the glow
    bool m_MasksCharaScene = true;               // 0x1231: m_CharaScene's models mask the glow
    u8 pad_1232[0x1234 - 0x1232];
    f32 m_Power = 1.0f;        // 0x1234
    f32 m_BlendFactor = 1.0f;  // 0x1238
    util::Sampler m_PointSampler;                // 0x1240
    s32 m_Quality = 0;                           // 0x12c0: set to 1 by the constructor, as gfx::post::Bloom's
    SceneObj* m_Scene = nullptr;                 // 0x12c8
    SceneObj* m_CharaScene = nullptr;            // 0x12d0
    Camera* m_Camera = nullptr;                  // 0x12d8: its constant buffer is passed to the mask
    Camera* m_CharaCamera = nullptr;             // 0x12e0: the same for m_CharaScene's mask
    nn::gfx::DepthStencilState m_StencilWrite;   // 0x12e8: writes 1 where the mask is drawn
    nn::gfx::DepthStencilState m_StencilTest;    // 0x1304: passes where the stencil is 1, clearing it
    std::unique_ptr<element::Manager> m_Elements[2];  // 0x1320: for m_Scene and m_CharaScene
    std::vector<void*> m_Pending;                // 0x1330 (not read by the decompiled code)
};
static_assert(sizeof(GlowFilter) == 0x1350, "GlowFilter layout");
static_assert(offsetof(GlowFilter, m_BloomShaders) == 0x630, "GlowFilter layout");
static_assert(offsetof(GlowFilter, m_BlurTargets) == 0xd20, "GlowFilter layout");
static_assert(offsetof(GlowFilter, m_Quality) == 0x12c0, "GlowFilter layout");
static_assert(offsetof(GlowFilter, m_Pending) == 0x1330, "GlowFilter layout");
static_assert(offsetof(GlowFilter::Params, m_Blend) == 0x10, "GlowFilter::Params layout");
static_assert(sizeof(GlowFilter::BlurParams) == 0x20, "GlowFilter::BlurParams layout");
static_assert(offsetof(GlowFilter::BlurParams, m_TexelStep) == 0x18, "GlowFilter::BlurParams layout");

}  // namespace gfx
