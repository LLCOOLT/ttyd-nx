#pragma once

// gfx::DecalRendererOnOcclusion (RTTI names). Only the slot 2 override and the parameters are
// decompiled so far; their names come from the property sets ("occlusiondecal",
// "occlusiondecal_postlighting"), the rest of the members are not mapped yet.

#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "util/ptr_holder.h"

namespace gfx {

class DecalRenderer;

class DecalRendererOnOcclusion : public RenderObj {
public:
    // How the decals blend (RTTI names the type; the values are not traced).
    enum BlendMode : s32;

    // Draws the decals of `renderer` (0x71003a457c).
    DecalRendererOnOcclusion(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer, BlendMode mode);

    // When the decals are drawn; picks the property set of the "visible" parameter.
    enum Pass {
        PASS_OCCLUSION = 1,     // "occlusiondecal"
        PASS_POST_LIGHTING = 2, // "occlusiondecal_postlighting"
    };

    // Nothing to wait for: the caller may delete the object at once (0x71003a57dc).
    bool destroy() override;
    // "visible" in the property set of the pass, and the shared "occlusiondecal/opacity", which
    // a renderer drawing with another's opacity does not write (0x71003a54cc).
    void exchangeParams(ParamArchive& archive) override;

    DecalRenderer* m_Renderer;  // 0x598: whose decals are drawn
    // The renderer whose opacity this one draws with, if not its own.
    DecalRendererOnOcclusion* m_OpacitySource;  // 0x5a0
    u8 pad_5a8[0x5c0 - 0x5a8];
    nn::gfx::BlendState m_Blend;                // 0x5c0
    nn::gfx::RasterizerState m_Rasterizer;      // 0x5e8
    nn::gfx::DepthStencilState m_DepthTest;     // 0x618
    nn::gfx::DepthStencilState m_DepthTestOff;  // 0x634
    s32 m_Pass;      // 0x650: a Pass
    u8 pad_654[0x788 - 0x654];
    UniformBuffer m_Uniform;  // 0x788: an OcclusionBlock
    f32 m_Opacity;   // 0x828
};

}  // namespace gfx
