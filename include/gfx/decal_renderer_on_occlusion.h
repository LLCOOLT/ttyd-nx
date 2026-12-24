#pragma once

// gfx::DecalRendererOnOcclusion. The parameter names come from the property sets
// ("occlusiondecal", "occlusiondecal_postlighting").

#include <stddef.h>
#include <memory>
#include <vector>

#include "gfx/decal_renderer.h"
#include "gfx/render_obj.h"
#include "gfx/util/sampler.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "util/ptr_holder.h"

namespace gfx {

class Camera;
class DecalRenderer;
class FrameBuffer;
class Shader;

/**
 * Draws the "occlusion_ex" decals of a DecalRenderer into another picture than the surface's colour: the
 * occlusion before the lighting, or the lit picture after it.
 */
class DecalRendererOnOcclusion : public RenderObj {
public:
    /**
     * How the decals blend (RTTI names the type; the values are named after the blend each picks, and are
     * also the Pass values: the mode is stored in m_Pass).
     */
    enum BlendMode : s32 {
        BLEND_MODE_MIN_ALPHA = 1,  // the smaller alpha, colour kept (the occlusion pass)
        BLEND_MODE_MULTIPLY = 2,   // the colour multiplied (the post-lighting pass)
    };

    /** Draws the decals of `renderer`. */
    DecalRendererOnOcclusion(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer, BlendMode mode);
    ~DecalRendererOnOcclusion() override;
    /** Writes the opacity (the source's, if any) into the constant buffer. */
    void calc() override;
    /** Draws the "occlusion_ex" decals into the first colour target of m_FrameBuffer. */
    void draw(CommandBuffer& buffer) override;

    /** When the decals are drawn; picks the property set of the "visible" parameter. */
    enum Pass {
        PASS_OCCLUSION = 1,     // "occlusiondecal"
        PASS_POST_LIGHTING = 2, // "occlusiondecal_postlighting"
    };

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    /**
     * "visible" in the property set of the pass, and the shared "occlusiondecal/opacity", which a renderer
     * drawing with another's opacity does not write.
     */
    void exchangeParams(ParamArchive& archive) override;

    DecalRenderer* m_Renderer;  // 0x598: whose decals are drawn
    // The renderer whose opacity this one draws with, if not its own.
    DecalRendererOnOcclusion* m_OpacitySource;  // 0x5a0
    Camera* m_Camera;  // 0x5a8: whose constants and eye the decals are drawn with
    std::weak_ptr<FrameBuffer> m_FrameBuffer;   // 0x5b0: the one draw renders into
    nn::gfx::BlendState m_Blend;                // 0x5c0
    nn::gfx::RasterizerState m_Rasterizer;      // 0x5e8
    nn::gfx::DepthStencilState m_DepthTest;     // 0x618
    nn::gfx::DepthStencilState m_DepthTestOff;  // 0x634
    s32 m_Pass;      // 0x650: a Pass (the constructor's BlendMode)
    // The shader variations and the number of values of each option, which give a variation's index.
    DecalShader m_Shader;  // 0x658
    // The depth texture's sampler (the first) and an unused one, both default.
    util::Sampler m_Samplers[2];                     // 0x688
    UniformBuffer m_Uniform;  // 0x788: an OcclusionBlock
    f32 m_Opacity;   // 0x828
};
static_assert(sizeof(DecalRendererOnOcclusion) == 0x830, "DecalRendererOnOcclusion layout");
static_assert(offsetof(DecalRendererOnOcclusion, m_Renderer) == 0x598, "DecalRendererOnOcclusion layout");
static_assert(offsetof(DecalRendererOnOcclusion, m_DepthTest) == 0x618, "DecalRendererOnOcclusion layout");
static_assert(offsetof(DecalRendererOnOcclusion, m_Opacity) == 0x828, "DecalRendererOnOcclusion layout");

}  // namespace gfx
