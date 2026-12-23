#pragma once

// gfx::post::Bloom (RTTI: `gfx::post::Bloom : gfx::ScreenSpaceObj, private gfx::UtilMixin`), the
// bloom pass. The parameter names come from the property set ("bloom"); the other member names
// are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <array>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

class CommandBuffer;
class Camera;
class SceneObj;

namespace post {

class Bloom : public ScreenSpaceObj, private UtilMixin {
public:
    // How the blur is computed: "expensiveOption" is the expensive quality.
    enum Quality {
        QUALITY_EXPENSIVE = 0,
        QUALITY_CHEAP = 1,
    };

    // The constant buffer of the bloom shader (only the values the constructor writes are mapped).
    struct Params {
        Params() : m_Threshold{3.5f, 1.0f, 3.5f, 1.0f}, m_Blend{0.2f, 1.0f, 0.0f, 0.0f} {}

        nn::util::Float4 m_Threshold;  // 0x00: threshold, power, custom threshold, custom power
        nn::util::Float4 m_Blend;      // 0x10: the blend factor, 1 when the bloom is enabled
        nn::util::Float4 m_Unused;     // 0x20: zeros (written by calc only)
    };
    // The constant buffer of one blur pass: a 9-tap Gaussian (the outer weights first, the
    // centre weight twice) and the step between the taps.
    struct BlurParams {
        f32 m_Weights[6];    // 0x00
        f32 m_TexelStep[2];  // 0x18
    };

    explicit Bloom(Manager& manager);  // 0x710090e618
    ~Bloom() override;                 // 0x710090f854

    void calc() override;                               // 0x710090ffa4
    void draw(CommandBuffer& buffer) override;          // 0x71009101e4
    bool onEvent(s32 event, const void* arg) override;  // 0x71009114f4
    // The "bloom" parameters (0x7100911a04).
    void exchangeParams(ParamArchive& archive) override;

    // Draws the elements that mask the bloom ("meshBloomMask"; inlined into draw); whether any were
    // drawn.
    bool _writeBloomMask(CommandBuffer& buffer);

    std::array<std::shared_ptr<Shader>, 10> m_BloomShaders;  // 0x630: "shader_pass" 0 to 9
    std::shared_ptr<Shader> m_MaskShader;       // 0x6d0: pass 0 with "is_mask_binarization"
    std::shared_ptr<Shader> m_CopyDepthShader;  // 0x6e0: "copy_depth2"
    UniformBuffer m_ParamBuffer;                // 0x6f0: Params
    // BlurParams of each size, horizontal then vertical.
    std::array<std::array<UniformBuffer, 2>, 4> m_BlurBuffers;  // 0x790
    ColorBuffer* m_HdrBuffer;                   // 0xc90: "full_r11g11b10"
    util::Sampler m_LinearSampler;              // 0xc98
    util::TextureSet m_BlurTargets[4];          // 0xd18: 800x450 down to 100x56
    util::TextureSet m_BlurWorkTargets[4];      // 0xf78: the same sizes
    ColorBuffer* m_LdrBuffer;                   // 0x11d8: "full_r8g8b8a8"
    nn::gfx::BlendState m_CopyBlend;            // 0x11e0: blend mode 11, max (combines a size into the next larger)
    nn::gfx::BlendState m_BloomBlend;           // 0x1208: blend mode 2, additive (composites the bloom into the frame)
    nn::gfx::BlendState m_MaskBlend;            // 0x1230: blend mode 5
    // The "bloom" settings the constant buffer is filled from.
    struct Settings {
        f32 m_Threshold = 1.0f;              // 0x00
        f32 m_Power = 1.0f;                  // 0x04
        f32 m_CustomThreshold = 1.0f;        // 0x08
        f32 m_CustomPower = 1.0f;            // 0x0c
        f32 m_BlendFactor = 1.0f;            // 0x10
        bool m_IsMaskBinarization = false;   // 0x14
        bool m_EnablesFastMode = false;      // 0x15
        bool m_EnablesBloom = true;          // 0x16
        bool m_EnablesSmoothFilter = false;  // 0x17
    };
    Settings m_Settings;  // 0x1258
    util::Sampler m_PointSampler;        // 0x1270
    s32 m_Quality = QUALITY_EXPENSIVE;   // 0x12f0: a Quality; the constructor ends with QUALITY_CHEAP
    SceneObj* m_Scene = nullptr;         // 0x12f8: whose elements mask the bloom
    Camera* m_Camera = nullptr;          // 0x1300: its constant buffer is passed to the mask
    bool m_UsesMeshBloomMask = false;    // 0x1308: "meshBloomMask"
    bool m_DrawsMeshBloomMask = false;   // 0x1309: m_UsesMeshBloomMask, latched by draw
    u8 pad_130a[0x130c - 0x130a];
    nn::gfx::DepthStencilState m_DepthTest;      // 0x130c: less-equal, no writes
    nn::gfx::DepthStencilState m_StencilWrite;   // 0x1328: writes 1 where the mask is drawn
    nn::gfx::DepthStencilState m_StencilEqual;   // 0x1344: passes where the stencil is 1, clearing it
    nn::gfx::DepthStencilState m_StencilNotEqual;  // 0x1360: passes where it is not, clearing it
};
static_assert(sizeof(Bloom) == 0x1380, "Bloom layout");
static_assert(offsetof(Bloom, m_BloomShaders) == 0x630, "Bloom layout");
static_assert(offsetof(Bloom, m_BlurWorkTargets) == 0xf78, "Bloom layout");
static_assert(offsetof(Bloom, m_Quality) == 0x12f0, "Bloom layout");
static_assert(offsetof(Bloom, m_StencilNotEqual) == 0x1360, "Bloom layout");
static_assert(offsetof(Bloom::Params, m_Unused) == 0x20, "Bloom::Params layout");
static_assert(sizeof(Bloom::BlurParams) == 0x20, "Bloom::BlurParams layout");
static_assert(offsetof(Bloom::BlurParams, m_TexelStep) == 0x18, "Bloom::BlurParams layout");
static_assert(sizeof(Bloom::Settings) == 0x18, "Bloom::Settings layout");
static_assert(offsetof(Bloom::Settings, m_EnablesSmoothFilter) == 0x17, "Bloom::Settings layout");

}  // namespace post
}  // namespace gfx
