#pragma once

// gfx::ColorMetalEffectRenderer (RTTI names): draws the scene's elements of shader type 0x1c (the
// colour-metal coating) nearest first, with a rainbow lookup texture scrolled over 60 frames and a
// metallic normal map. Member names are invented (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "types.h"

namespace gfx {

class Camera;
class SceneObj;

// What gives the renderer its frame rate (only the rate is read).
struct FrameRateSource {
    u8 pad_0[0x10];
    f32 m_FrameRate;  // 0x10: frames this frame stands for
};
static_assert(offsetof(FrameRateSource, m_FrameRate) == 0x10, "FrameRateSource layout");

class ColorMetalEffectRenderer : public RenderObj {
public:
    // The shader type of the elements drawn.
    static const s32 SHADER_TYPE = 0x1c;

    // The constants (0x10 bytes, slot 0xc of the pixel stage).
    struct Constants {
        f32 m_Scroll;  // 0x00: m_Time / 60, clamped to [0, 1]
        u8 pad_4[0x10 - 0x4];
    };

    explicit ColorMetalEffectRenderer(Manager& manager);  // 0x71003aa730
    ~ColorMetalEffectRenderer() override;                 // 0x71003aaa54

    // Nothing to wait for: the caller may delete the object at once (0x71003ab080).
    bool destroy() override;
    // Looks the textures up until they are found and advances the scroll (0x71003aac34).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x71003aad58

    SceneObj* m_Scene = nullptr;                // 0x598: whose elements are drawn
    Camera* m_Camera = nullptr;                 // 0x5a0: whose constants the draw binds
    nn::gfx::DescriptorSlot m_RainbowLut;       // 0x5a8: "Cmn_Lut_Rainbow"
    util::Sampler m_LutSampler;                 // 0x5b0
    nn::gfx::DescriptorSlot m_MetallicNormal;   // 0x630: "Cmn_Metallic_NM"
    util::Sampler m_NormalSampler;              // 0x638
    UniformBuffer m_Constants;                  // 0x6b8
    f32 m_Time = 0.0f;                          // 0x758: frames, wrapped at 60
    FrameRateSource* m_FrameRate;               // 0x760
};
static_assert(sizeof(ColorMetalEffectRenderer) == 0x770, "ColorMetalEffectRenderer layout");
static_assert(offsetof(ColorMetalEffectRenderer, m_Scene) == 0x598, "ColorMetalEffectRenderer layout");
static_assert(offsetof(ColorMetalEffectRenderer, m_FrameRate) == 0x760, "ColorMetalEffectRenderer layout");
static_assert(sizeof(ColorMetalEffectRenderer::Constants) == 0x10, "ColorMetalEffectRenderer::Constants layout");

}  // namespace gfx
