// gfx::ModelFadeRenderer.
//
// Lambda numbers: _drawOpaque's filter and sort are $_0 and $_1, _drawTranslucency's $_2 and $_3,
// the constructor's sampler setup $_4 and _initializeState's $_5-$_7, so the functions come in that
// order here.

#include "gfx/model_fade_renderer.h"

#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(ModelFadeRenderer, m_Target) == 0x618, "");
static_assert(offsetof(ModelFadeRenderer, m_Shader) == 0x6b0, "");
static_assert(offsetof(ModelFadeRenderer, m_OpaqueBlend) == 0x720, "");
static_assert(offsetof(ModelFadeRenderer, m_Speed) == 0x760, "");

// FAKE: always_inline (docs/FAKES.md): main has the clear and the target set up written out in
// both passes.
__attribute__((always_inline)) void ModelFadeRenderer::bindTarget(CommandBuffer& buffer) {
    nn::gfx::DepthStencilView* depth;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        depth = frame->getDepthBuffer()->m_Targets.get();
    }
    const nn::gfx::ColorTargetView* target = m_Target.m_Texture->m_Targets.get();
    buffer.current().ClearColor(m_Target.m_Texture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    buffer.current().SetRenderTargets(1, &target, depth);
    f32 width = static_cast<f32>(m_Target.m_Width);
    f32 height = static_cast<f32>(m_Target.m_Height);
    g_Manager->setViewport(buffer, width, height);
}

bool ModelFadeRenderer::_drawOpaque(CommandBuffer& buffer) {
    // 0x710095ec74 (the filter)
    // 0x710095ed64 (the sort)
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) {
            return (e->m_BlendType == 0 || e->m_BlendType == 6) && e->m_ShaderType == 0x18;
        },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count == 0) {
        return false;
    }
    bindTarget(buffer);
    buffer.current().SetBlendState(&m_OpaqueBlend);
    buffer.current().SetDepthStencilState(&m_OpaqueDepth);
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0xb);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    return true;
}

s32 ModelFadeRenderer::_drawTranslucency(CommandBuffer& buffer, bool targetSet) {
    // 0x710095ee48 (the filter)
    // 0x710095ef34 (the sort, by blend rank, then back to front)
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_BlendType != 0 && e->m_ShaderType == 0x18; },
        [](const element::Element* a, const element::Element* b) {
            u32 rankA = a->getBlendRank();
            u32 rankB = b->getBlendRank();
            if (rankA < rankB) {
                return true;
            }
            if (rankA > rankB) {
                return false;
            }
            return a->m_Depth > b->m_Depth;
        });
    if (count == 0) {
        return 0;
    }
    if (!targetSet) {
        bindTarget(buffer);
    }
    buffer.current().SetBlendState(&m_TranslucentBlend);
    buffer.current().SetDepthStencilState(&m_TranslucentDepth);
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0xb);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    return count;
}

// 0x710095dd18
ModelFadeRenderer::ModelFadeRenderer(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(1)), m_Renderer(m_Manager->m_Renderer) {
    // 0x710095eba0
    m_Target.initialize(1600, 900, nn::gfx::ImageFormat_R16_G16_B16_A16_Float, nullptr,
                        [](nn::gfx::SamplerInfo& info) {
                            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                        });
    m_Shader = std::make_shared<Shader>("forward", "resolve_fade");
    m_Shader->selectProgram();
    _initializeState();
}

void ModelFadeRenderer::_initializeState() {
    // 0x710095f0d0
    util::InitializeDepthStencilState(&m_OpaqueDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDefault();
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(false);
    });
    // 0x710095f1cc
    util::InitializeDepthStencilState(&m_TranslucentDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDefault();
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
    // FAKE: (docs/FAKES.md) the blend states' addresses formed from `this` as integers: main forms
    // them again at each call instead of keeping the constructor's in saved registers.
    // 0x710095f2c8
    util::InitializeBlendState(
        reinterpret_cast<nn::gfx::BlendState*>(reinterpret_cast<uintptr_t>(this) +
                                               offsetof(ModelFadeRenderer, m_TranslucentBlend)),
        1, 1, 0xf, true, [](nn::gfx::BlendTargetStateInfo& info, int) {
        info.SetDefault();
        info.SetBlendEnabled(true);
        info.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_OneMinusSourceAlpha);
        info.SetColorBlendFunction(nn::gfx::BlendFunction_Add);
        info.SetSourceColorBlendFactor(nn::gfx::BlendFactor_SourceAlpha);
        info.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
        info.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_One);
        info.SetAlphaBlendFunction(nn::gfx::BlendFunction_Add);
        info.SetChannelMask(0xf);
    });
    util::InitializeBlendState(reinterpret_cast<nn::gfx::BlendState*>(reinterpret_cast<uintptr_t>(this) +
                                                                      offsetof(ModelFadeRenderer, m_OpaqueBlend)),
                               0, 1, 0xf, false);
}

// 0x710095ea1c (the deleting destructor is 0x710095eac0)
ModelFadeRenderer::~ModelFadeRenderer() {}

// 0x710095e0ac
bool ModelFadeRenderer::destroy() {
    m_Target.finalize();
    m_OpaqueDepth.Finalize(&g_Manager->m_Device);
    m_TranslucentDepth.Finalize(&g_Manager->m_Device);
    util::FinalizeBlendState(&m_TranslucentBlend);
    util::FinalizeBlendState(&m_OpaqueBlend);
    return true;
}

// 0x710095e198
void ModelFadeRenderer::calc() {
    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        ModelFadeComponent* component = FindComponent<ModelFadeComponent>(model);
        if (component != nullptr) {
            component->calcFade(m_Speed != nullptr ? m_Speed->m_FrameRate : 1.0f);
        }
    }
}

// 0x710095e25c
void ModelFadeRenderer::draw(CommandBuffer& buffer) {
    m_Renderer->clearDrawCache();
    bool targetSet = _drawOpaque(buffer);
    s32 translucentCount = _drawTranslucency(buffer, targetSet);

    // Nothing was drawn into the target: leave the frame buffer alone.
    if (!targetSet && translucentCount == 0) {
        return;
    }

    // Resolve the texture onto the frame buffer.
    std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setRenderTargets(buffer);
    m_Manager->setScreenViewport(buffer);
    m_Shader->m_Program->Load(&buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_Target.m_TextureSlot,
                                          m_Target.m_SamplerSlot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x710095e950
bool ModelFadeRenderer::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        const f32* size = static_cast<const f32*>(arg);
        m_Target.resize(size[0], size[1]);
    }
    return event == 0;
}

}  // namespace gfx
