#pragma once

// gfx::post::Tonemap (RTTI name): the tone mapping and vignette pass. Only the parameters are
// decompiled so far; their names come from the property sets ("tonemap/triple", "vignette"), the
// rest of the members are not mapped yet.

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"

namespace gfx {
namespace post {

class Tonemap : public ScreenSpaceObj {
public:
    // The curve of the "tonemap/triple" parameters.
    struct Curve {
        f32 m_MaxBrightness = 1.0f;        // 0x00
        f32 m_Contrast = 1.0f;             // 0x04
        f32 m_LinearSectionStart = 0.22f;   // 0x08
        f32 m_LinearSectionLength = 0.4f;  // 0x0c
        f32 m_BlackTightness = 1.33f;       // 0x10
        f32 m_BlackPedestal = 0.0f;        // 0x14
        f32 m_Exponent = 1.0f;             // 0x18
    };

    // The "vignette" parameters.
    struct Vignette {
        bool m_IsVisible = false;       // 0x00: "visible"
        s32 m_Type = 0;                     // 0x04
        f32 m_Radius = 0.0f;                   // 0x08
        f32 m_Falloff = 0.0f;                  // 0x0c
        f32 m_Softness = 0.0f;                 // 0x10
        bool m_IsEllipse = false;               // 0x14: "ellipse"
        f32 m_DitherIntensity = 0.0f;   // 0x18
    };

    explicit Tonemap(Manager& manager);  // 0x7100913ddc
    ~Tonemap() override;                 // 0x7100914228

    // The parameters (0x71009147fc).
    void exchangeParams(ParamArchive& archive) override;

    // The constant buffer: the curve in the form the shader evaluates (Uchimura's filmic curve) and
    // the vignette (provisional names).
    struct Params {
        f32 m_MaxBrightness;     // 0x00
        f32 m_Contrast;          // 0x04
        f32 m_LinearStart;       // 0x08
        f32 m_BlackTightness;    // 0x0c
        f32 m_BlackPedestal;     // 0x10
        f32 m_LinearEnd;         // 0x14: where the shoulder starts
        f32 m_ShoulderRange;     // 0x18: the max brightness less the shoulder's start
        f32 m_ShoulderScale;     // 0x1c
        f32 m_Exponent;          // 0x20
        f32 m_VignetteRadius;    // 0x24: the radius of type 0, the falloff of the others
        f32 m_VignetteSoftness;  // 0x28
        f32 m_VignetteAspect;    // 0x2c: 1 for an ellipse, 9/16 for a circle
        f32 m_DitherIntensity;   // 0x30
    };

    // Writes the constant buffer (0x710091447c).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x71009145ac

    // The shader of each vignette variant (none, the type 0 vignette, the others), for a curve
    // exponent of 1 and for the others.
    static const s32 VARIANT_COUNT = 3;
    u8 pad_614[0x618 - 0x614];
    std::shared_ptr<Shader> m_LinearShaders[VARIANT_COUNT];  // 0x618
    std::shared_ptr<Shader> m_CurveShaders[VARIANT_COUNT];   // 0x648
    UniformBuffer m_ParamBuffer;  // 0x678: 0x34 bytes
    Curve m_Curve;         // 0x718
    Vignette m_Vignette;   // 0x734
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x750: of the screen texture's sampler
    nn::gfx::Sampler m_Sampler;             // 0x758: linear, no mipmaps
};
static_assert(sizeof(Tonemap) == 0x7d0, "Tonemap layout");
static_assert(offsetof(Tonemap, m_LinearShaders) == 0x618, "Tonemap layout");
static_assert(offsetof(Tonemap, m_Sampler) == 0x758, "Tonemap layout");
static_assert(sizeof(Tonemap::Curve) == 0x1c, "Tonemap::Curve layout");
static_assert(offsetof(Tonemap::Curve, m_Exponent) == 0x18, "Tonemap::Curve layout");
static_assert(sizeof(Tonemap::Vignette) == 0x1c, "Tonemap::Vignette layout");
static_assert(offsetof(Tonemap::Vignette, m_DitherIntensity) == 0x18, "Tonemap::Vignette layout");
static_assert(sizeof(Tonemap::Params) == 0x34, "Tonemap::Params layout");
static_assert(offsetof(Tonemap::Params, m_ShoulderRange) == 0x18, "Tonemap::Params layout");
static_assert(offsetof(Tonemap::Params, m_DitherIntensity) == 0x30, "Tonemap::Params layout");

}  // namespace post
}  // namespace gfx
