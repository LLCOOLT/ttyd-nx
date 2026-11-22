#pragma once

// gfx::DecalRenderer, gfx::DecalRendererOnShadow (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include <functional>

#include "gfx/render_obj.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"

namespace gfx {

class SceneObj;

class DecalRenderer : public RenderObj, private UtilMixin {
public:
    // The receive-mask states are built for each of these (provisional name).
    static const s32 MASK_VARIANT_COUNT = 4;

    explicit DecalRenderer(Manager& manager);  // 0x710039ae04
    // Which decals drawEx draws (RTTI names the type; the values are invented after their callers).
    enum DrawPass : s32 {
        DRAW_PASS_DEFAULT = 0,          // draw's
        DRAW_PASS_KURURIN = 1,          // "KururinDecal"
        DRAW_PASS_AFTER_GRASS = 2,      // "DeferredDecalAfterGrass"
        DRAW_PASS_SHADOW = 3,           // DecalRendererOnShadow's
        DRAW_PASS_POST_LIGHTING = 4,    // "PostLightingDecal", "AR_PostLightingDecal"
        DRAW_PASS_POST_REFLECTION = 5,  // "PostReflectionDecal"
        DRAW_PASS_FORWARD = 6,          // "ForwardDecal"
    };
    // What drawEx passes its filter for each decal (not mapped).
    struct LocalData;

    // Nothing to wait for: the caller may delete the object at once (0x71003a57cc).
    bool destroy() override;
    // The "decal" parameters, with the "kururin" ones inside (0x71003a3e54).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the default pass, without a filter (0x71003a156c).
    void draw(CommandBuffer& buffer) override;

    // Draws the decals of `pass` that `filter` accepts, or all of them without one (0x71003a159c;
    // the two flags are not traced).
    void drawEx(CommandBuffer& buffer, DrawPass pass, bool first, bool second,
                std::function<bool(const LocalData&)> filter);
    // Marks the elements that receive the decals in the stencil (inlined into drawEx; the flag
    // is not traced).
    void _drawReceiveMask(CommandBuffer& buffer, bool second);

    SceneObj* m_Scene;  // 0x5b0: whose elements receive the decals
    u8 pad_5b8[0x5d0 - 0x5b8];
    nn::gfx::BlendState m_Blends[11];  // 0x5d0
    u8 pad_788[0x790 - 0x788];
    nn::gfx::RasterizerState m_Rasterizers[2];      // 0x790
    nn::gfx::DepthStencilState m_DepthStencils[2];  // 0x7f0
    // The receive-mask states, ten kinds for each variant (provisional name).
    nn::gfx::DepthStencilState m_MaskStates[10][MASK_VARIANT_COUNT];  // 0x828
    nn::gfx::DepthStencilState m_DepthTest;     // 0xc88
    nn::gfx::DepthStencilState m_DepthTestOff;  // 0xca4
    u8 pad_cc0[0x1090 - 0xcc0];
    UniformBuffer m_Uniform;  // 0x1090: an UniformBlock
    u8 pad_1130[0xd4d0 - 0x1130];
    // ExtraBlocks: one with an opacity of 1, one with m_OnForwardShadowOpacity (provisional names).
    UniformBuffer m_OpaqueExtra;  // 0xd4d0
    UniformBuffer m_ShadowExtra;  // 0xd570
    f32 m_OnForwardShadowOpacity;  // 0xd610: "OnForward_ShadowOpacity"
    u8 pad_d614[0xd640 - 0xd614];
    // The "kururin" decal's states (provisional names).
    nn::gfx::RasterizerState m_KururinRasterizer;     // 0xd640
    nn::gfx::DepthStencilState m_KururinMaskWrite;    // 0xd670
    nn::gfx::DepthStencilState m_KururinMaskTest;     // 0xd68c
    nn::gfx::BlendState m_KururinBlend;               // 0xd6a8
    nn::gfx::RasterizerState m_KururinDrawRasterizer;  // 0xd6d0
    nn::gfx::DepthStencilState m_KururinDraw;         // 0xd700
    u8 pad_d71c[0xd730 - 0xd71c];
    f32 m_KururinEdgeColor;        // 0xd730: "kururin/EdgeColor"
};

class DecalRendererOnShadow : public RenderObj, private UtilMixin {
public:
    ~DecalRendererOnShadow() override;  // 0x71003a422c
    // Nothing to wait for: the caller may delete the object at once (0x71003a57d4).
    bool destroy() override;
    // Nothing to update (0x71003a444c).
    void calc() override;
    // Draws the shadow pass of the decal renderer it belongs to (0x71003a4450).
    void draw(CommandBuffer& buffer) override;

    // Draws the decals of the shadow pass and their receive masks; `skipsSecond` leaves out the
    // second drawEx (0x71003a4458; provisional name).
    void drawShadow(CommandBuffer& buffer, bool skipsSecond);

    DecalRenderer* m_Renderer;  // 0x5b0: the decal renderer it belongs to
    u8 pad_5b8[0x5c0 - 0x5b8];
    // The shadow texture bound to texture slot 11 after the decals, with m_ShadowSampler
    // (provisional names; the use of m_Sampler is not traced).
    Texture* m_ShadowTexture;       // 0x5c0
    util::Sampler m_Sampler;        // 0x5c8
    util::Sampler m_ShadowSampler;  // 0x648
};

}  // namespace gfx
