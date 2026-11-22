// gfx::DecalRenderer, gfx::DecalRendererOnShadow, gfx::DecalRendererOnOcclusion.

#include "gfx/decal_renderer.h"

#include <cstddef>

#include "gfx/decal_renderer_on_occlusion.h"
#include "gfx/element.h"
#include "gfx/make_function.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

static_assert(offsetof(DecalRenderer, m_Blends) == 0x5d0, "");
static_assert(offsetof(DecalRenderer, m_MaskStates) == 0x828, "");
static_assert(offsetof(DecalRenderer, m_Uniform) == 0x1090, "");
static_assert(offsetof(DecalRenderer, m_OnForwardShadowOpacity) == 0xd610, "");
static_assert(offsetof(DecalRenderer, m_KururinDraw) == 0xd700, "");
static_assert(offsetof(DecalRenderer, m_KururinEdgeColor) == 0xd730, "");
static_assert(offsetof(DecalRendererOnOcclusion, m_Pass) == 0x650, "");
static_assert(offsetof(DecalRendererOnShadow, m_Renderer) == 0x5b0, "");
static_assert(offsetof(DecalRendererOnShadow, m_ShadowSampler) == 0x648, "");
static_assert(offsetof(DecalRendererOnOcclusion, m_Opacity) == 0x828, "");

namespace {

// The decal shader's constant buffer (its fill function's signature names it; the fields are
// named after the values the constructor writes).
struct UniformBlock {
    nn::util::FloatColumnMajor4x3 m_Matrices[2];  // 0x000: two identity matrices
    u8 pad_060[0x360 - 0x060];
    nn::util::Float4 m_Params[6];  // 0x360
    f32 m_Extra[8];               // 0x3c0: cleared
};

// The second constant buffer of a decal draw: the opacity it is drawn with.
struct ExtraBlock {
    f32 m_Opacity;  // 0x00
};

// The occlusion decals' constant buffer.
struct OcclusionBlock {
    nn::util::Float4 m_Color;  // 0x00
};

}  // namespace

// Incomplete: only the states, their set-up functions and the constant buffers' fills are
// written; the shaders, samplers, frame buffers and vertex data are not decompiled yet (the
// function stays U).
DecalRenderer::DecalRenderer(Manager& manager) : RenderObj(manager) {
    util::InitializeBlendState(&m_Blends[0], 7, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[0];
    util::InitializeBlendState(&m_Blends[1], 6, 3, nn::gfx::ChannelMask_All, true,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   if (index != 0) {
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                   }
                               });
    m_Finalizer += &m_Blends[1];
    util::InitializeBlendState(&m_Blends[2], 6, 3, nn::gfx::ChannelMask_All, true,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   switch (index) {
                                   case 1:
                                       info.SetChannelMask(nn::gfx::ChannelMask_Blue);
                                       break;
                                   case 2:
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                       break;
                                   }
                               });
    m_Finalizer += &m_Blends[2];
    util::InitializeBlendState(&m_Blends[3], 6, 3, nn::gfx::ChannelMask_All, true,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   if (index == 2) {
                                       info.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green |
                                                           nn::gfx::ChannelMask_Alpha);
                                   }
                               });
    m_Finalizer += &m_Blends[3];
    util::InitializeBlendState(&m_Blends[4], 8, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[4];
    util::InitializeBlendState(&m_Blends[5], 9, 3, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[5];
    util::InitializeBlendState(&m_Blends[6], 10, 1, nn::gfx::ChannelMask_Red, false);
    m_Finalizer += &m_Blends[6];
    util::InitializeBlendState(&m_Blends[7], 3, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[7];
    util::InitializeBlendState(&m_Blends[8], 3, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[8];
    util::InitializeBlendState(&m_Blends[9], 12, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[9];
    util::InitializeBlendState(&m_Blends[10], 0, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_Blends[10];

    util::InitializeRasterizerState(&m_Rasterizers[0], nullptr, &m_Finalizer);
    util::InitializeRasterizerState(
        &m_Rasterizers[1],
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetDepthClipEnabled(true);
        },
        &m_Finalizer);

    util::InitializeDepthStencilState(
        &m_DepthStencils[0],
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(4);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            back.SetStencilRef(4);
        },
        &m_Finalizer);

    // The receive-mask states of each variant: the first one tests the depth, the last two test
    // the stencil bit 8 too.
    for (s32 i = 0; i < MASK_VARIANT_COUNT; i++) {
        bool testsDepth = i == 0;
        bool testsStencil = i == 2 || i == 3;
        u8 stencilBit = testsStencil << 3;
        util::InitializeDepthStencilState(
            &m_MaskStates[0][i],
            [testsDepth, testsStencil, stencilBit](nn::gfx::DepthStencilStateInfo& info) {
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                if (testsStencil) {
                    // FAKE: the capture is copied before the first store (see $_12).
                    u8 ref = stencilBit;
                    info.SetStencilTestEnabled(true);
                    info.SetStencilWriteMask(0);
                    nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                    front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
                    front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
                    front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                    front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                    info.SetStencilReadMask(ref);
                    front.SetStencilRef(ref);
                }
            },
            &m_Finalizer);
        // The later states take the depth test as a byte (main tests it against zero).
        u8 depthTest = testsDepth;
        u8 maskBit = 0x80;
        util::InitializeDepthStencilState(
            &m_MaskStates[3][i],
            [depthTest, stencilBit, maskBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (main loads them all
                // first; read from the closure, each one is reloaded after every store).
                u8 testsDepth = depthTest;
                u8 ref = stencilBit;
                u8 mask = maskBit;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(mask | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        u8 shadowBit = 0x40;
        util::InitializeDepthStencilState(
            &m_MaskStates[4][i],
            [stencilBit, testsDepth, maskBit, shadowBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 mask = maskBit;
                u8 shadow = shadowBit;
                u8 ref = stencilBit;
                bool depthTest = testsDepth;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(depthTest);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(mask | shadow | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Less);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[5][i],
            [depthTest, stencilBit, shadowBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                u8 ref = stencilBit;
                u8 shadow = shadowBit;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(shadow | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[6][i],
            [depthTest, stencilBit, maskBit, shadowBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                u8 mask = maskBit;
                u8 shadow = shadowBit;
                u8 ref = stencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(mask | shadow | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(shadow | ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(shadow | ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[7][i],
            [depthTest, stencilBit, maskBit, shadowBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                u8 mask = maskBit;
                u8 shadow = shadowBit;
                u8 ref = stencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(mask | shadow | ref);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[8][i],
            [depthTest, stencilBit, maskBit, shadowBit](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                u8 mask = maskBit;
                u8 shadow = shadowBit;
                u8 ref = stencilBit;
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetStencilReadMask(ref | mask | shadow);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(ref | mask);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(ref | mask);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[1][i],
            [depthTest, testsStencil](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the depth test is copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                u8 bits = testsStencil ? 0x88 : 0x80;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(bits);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(bits);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(bits);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[2][i],
            [depthTest, testsStencil](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the captures are copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                bool stencil = testsStencil;
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(stencil ? 0x88 : 0x80);
                info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditFrontStencilStateInfo().SetStencilRef(stencil ? 8 : 0);
                info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                info.EditBackStencilStateInfo().SetStencilRef(stencil ? 8 : 0);
            },
            &m_Finalizer);
        util::InitializeDepthStencilState(
            &m_MaskStates[9][i],
            [depthTest](nn::gfx::DepthStencilStateInfo& info) {
                // FAKE: the depth test is copied before the first store (see $_12).
                u8 testsDepth = depthTest;
                info.SetStencilWriteMask(7);
                info.SetDepthWriteEnabled(false);
                info.SetStencilTestEnabled(true);
                info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
                info.SetDepthTestEnabled(testsDepth);
                info.SetStencilReadMask(7);
                nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
                front.SetStencilRef(4);
                nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
                back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
                back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            },
            &m_Finalizer);
    }
    util::InitializeDepthStencilState(
        &m_DepthTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthTestOff,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
        },
        &m_Finalizer);

    m_Uniform.fill<UniformBlock>(MakeFunction<void(UniformBlock*)>([](UniformBlock* block) {
        nn::util::MatrixStore(&block->m_Matrices[0], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        nn::util::Vector4fType params0 = {nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f)};
        nn::util::VectorStore(&block->m_Params[0], params0);
        nn::util::Vector4fType params1 = {nn::util::neon::VectorSet(1.0f, 1.0f, 0.0f, 0.0f)};
        nn::util::VectorStore(&block->m_Params[1], params1);
        nn::util::Vector4fType params2 = {nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f, 0.0f)};
        nn::util::VectorStore(&block->m_Params[2], params2);
        nn::util::Vector4fType params3 = {nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 1.0f)};
        nn::util::VectorStore(&block->m_Params[3], params3);
        nn::util::Vector4fType params4 = {nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 1.0f)};
        nn::util::VectorStore(&block->m_Params[4], params4);
        nn::util::Vector4fType params5 = {nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 1.0f)};
        nn::util::VectorStore(&block->m_Params[5], params5);
        nn::util::MatrixStore(&block->m_Matrices[1], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        for (f32& value : block->m_Extra) {
            value = 0.0f;
        }
    }));
    m_OpaqueExtra.fill<ExtraBlock>(MakeFunction<void(ExtraBlock*)>([](ExtraBlock* block) { block->m_Opacity = 1.0f; }));
    m_Finalizer += &m_OpaqueExtra;
    m_ShadowExtra.fill<ExtraBlock>(
        MakeFunction<void(ExtraBlock*)>([this](ExtraBlock* block) { block->m_Opacity = m_OnForwardShadowOpacity; }));
    m_Finalizer += &m_ShadowExtra;

    util::InitializeRasterizerState(&m_KururinRasterizer, nullptr, &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_KururinMaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_KururinMaskTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(1);
            info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            info.EditFrontStencilStateInfo().SetStencilRef(1);
            info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            info.EditBackStencilStateInfo().SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_KururinBlend, 0, 1, nn::gfx::ChannelMask_All, false);
    m_Finalizer += &m_KururinBlend;
    util::InitializeRasterizerState(
        &m_KururinDrawRasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetDefault();
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
            info.SetFillMode(nn::gfx::FillMode_Solid);
            info.SetDepthClipEnabled(true);
            info.SetScissorEnabled(true);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_KururinDraw,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(1);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(1);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
}

bool DecalRenderer::destroy() {
    return true;
}

void DecalRenderer::draw(CommandBuffer& buffer) {
    drawEx(buffer, DRAW_PASS_DEFAULT, false, false, nullptr);
}

// Incomplete: only the receive mask and the pickup of the decal elements (shader 7) are written;
// the drawing of the decals is not decompiled yet (the function stays U).
void DecalRenderer::drawEx(CommandBuffer& buffer, DrawPass pass, bool first, bool second,
                           std::function<bool(const LocalData&)> filter) {
    // FAKE: main has a lambda without a std::function of its own between the constructor's and
    // _drawReceiveMask's ($_27); this local one keeps the numbers of the later lambdas (FAKES.md).
    auto drawReceiveMask = [this, &buffer, second]() { _drawReceiveMask(buffer, second); };
    drawReceiveMask();
    element::Filter isDecal = element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 7; });
    m_Scene->m_ElementManager->pickup(isDecal, 0);
}

void DecalRenderer::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_OnForwardShadowOpacity = 0.5f;
        m_KururinEdgeColor = 0.9f;
    }
    archive.pushPrefix("decal");
    archive.exchange("OnForward_ShadowOpacity", &m_OnForwardShadowOpacity, m_OnForwardShadowOpacity);
    archive.pushPrefix("kururin");
    archive.exchange("EdgeColor", &m_KururinEdgeColor, m_KururinEdgeColor);
    archive.popPrefix();
    archive.popPrefix();
}

// Incomplete: only the pickup of the receiving elements (shader 6) is written; the drawing of the
// mask is not decompiled yet.
void DecalRenderer::_drawReceiveMask(CommandBuffer& buffer, bool second) {
    m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 6; },
        element::MakeCompare([](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; }));
}

bool DecalRendererOnShadow::destroy() {
    return true;
}

void DecalRendererOnShadow::calc() {}

void DecalRendererOnShadow::draw(CommandBuffer& buffer) {
    drawShadow(buffer, false);
}

DecalRendererOnShadow::~DecalRendererOnShadow() {
    m_Finalizer.finalize();
}

void DecalRendererOnShadow::drawShadow(CommandBuffer& buffer, bool skipsSecond) {
    if ((m_Renderer->m_HideFlags & 7) != 0) {
        return;
    }
    m_Renderer->drawEx(buffer, DecalRenderer::DRAW_PASS_SHADOW, false, skipsSecond, nullptr);
    if (!skipsSecond) {
        m_Renderer->drawEx(buffer, DecalRenderer::DRAW_PASS_SHADOW, true, false, nullptr);
    }
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
}

// Incomplete: only the states and the constant buffer's fill are written; the samplers and the
// shader are not decompiled yet (the function stays U).
DecalRendererOnOcclusion::DecalRendererOnOcclusion(Manager& manager, ::util::PtrHolder<DecalRenderer> renderer,
                                                   BlendMode mode)
    : RenderObj(manager), m_Renderer(renderer.get()) {
    util::InitializeRasterizerState(&m_Rasterizer, [](nn::gfx::RasterizerStateInfo& info) {
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetDepthClipEnabled(true);
    });
    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    });
    util::InitializeDepthStencilState(&m_DepthTestOff, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
    m_Uniform.fill<OcclusionBlock>(MakeFunction<void(OcclusionBlock*)>([](OcclusionBlock* block) {
        block->m_Color = {1.0f, 0.0f, 0.0f, 0.0f};
    }));
}

DecalRendererOnOcclusion::~DecalRendererOnOcclusion() {
    util::FinalizeBlendState(&m_Blend);
    m_Rasterizer.Finalize(&g_Manager->m_Device);
    m_DepthTest.Finalize(&g_Manager->m_Device);
    m_DepthTestOff.Finalize(&g_Manager->m_Device);
    m_Samplers[0].finalize();
    m_Samplers[1].finalize();
    m_Uniform.finalize();
}

void DecalRendererOnOcclusion::calc() {
    OcclusionBlock* block = m_Uniform.map<OcclusionBlock>();
    if (block == nullptr) {
        return;
    }
    const DecalRendererOnOcclusion* source = m_OpacitySource != nullptr ? m_OpacitySource : this;
    vst1q_f32(&block->m_Color.x, vld1q_lane_f32(&source->m_Opacity, vdupq_n_f32(0.0f), 0));
    // Stays U: main keeps the mapped buffer in x19 (this) rather than x20 for the unmap.
    m_Uniform.unmap();
}

bool DecalRendererOnOcclusion::destroy() {
    return true;
}

void DecalRendererOnOcclusion::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Opacity = 0.5f;
    }
    switch (m_Pass) {
    case PASS_OCCLUSION:
        archive.pushPrefix("occlusiondecal");
        break;
    case PASS_POST_LIGHTING:
        archive.pushPrefix("occlusiondecal_postlighting");
        break;
    }
    exchangeVisible(archive);
    archive.popPrefix();
    if (m_OpacitySource == nullptr || archive.m_IsReading) {
        archive.pushPrefix("occlusiondecal");
        archive.exchange("opacity", &m_Opacity, m_Opacity);
        archive.popPrefix();
    }
}

}  // namespace gfx
