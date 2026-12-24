// gfx::ModelTranslucentRenderer: the models that are translucent as a whole. Keep the functions in this
// order: the names of the file's lambdas are numbered by it.

#include "gfx/model_translucent_renderer.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(ModelTranslucentRenderer, m_Shaders) == 0x630, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Blend) == 0x6e8, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Sampler) == 0x720, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Scene) == 0x7a8, "");

/** Has nothing to update. */
void ModelTranslucentRenderer::calc() {}

/** Finalizes the states and hands the object to the manager's delayed deletion. */
bool ModelTranslucentRenderer::destroy() {
    m_Finalizer.finalize();
    return ScreenSpaceObj::destroy();
}

/**
 * Draws each translucent model in three passes: its elements into the colour target (phase 0, over a cleared
 * depth), the depth again (phase 1 shader binding), then the result resolved onto the model's own texture
 * (phase 1), which ModelTranslucentComponent::drawTranslucent later blends in.
 */
void ModelTranslucentRenderer::draw(CommandBuffer& buffer) {
    SceneObj* scene = m_Scene;
    element::Manager* elements = scene->m_ElementManager.get();
    ColorBuffer* colorTarget = *m_ColorTarget;
    scene->waitUpdateTask();
    bool drawn = false;
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        ModelTranslucentComponent* component = FindComponent<ModelTranslucentComponent>(model);
        if (component == nullptr || !component->isTranslucent()) {
            continue;
        }
        s32 count = elements->pickup(
            [component](const element::Element* e) {
                const ModelTranslucentComponent* owner = e->m_Owner.get<ModelTranslucentComponent>();
                bool noOwner = owner == nullptr;
                bool drawn;
                if (!noOwner) {
                    drawn = owner == component && e->m_CollectType == element::COLLECT_DEFAULT;
                }
                return !noOwner && drawn;
            },
            element::Manager::PICKUP_SORTED);
        if (count == 0) {
            continue;
        }

        // The model's elements, drawn over the depth they write.
        nn::gfx::DepthStencilView* depth = m_DepthTarget->m_Targets.get();
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        {
            const nn::gfx::ColorTargetView* target = colorTarget->m_Targets.get();
            const nn::gfx::DepthStencilView* depthView = m_DepthTarget->m_Targets.get();
            s32 count = target != nullptr ? 1 : 0;
            buffer.current().SetRenderTargets(count, &target, depthView);
        }
        m_Manager->setScreenViewport(buffer);
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        m_Shaders[0]->m_Program->Load(&buffer.current());
        component->bindUniforms(buffer);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthWrite);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP, 0, 4);
        m_Renderer->clearDrawCache();
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthTestWrite);
        elements->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_MODEL_FADE_GI);

        // Resolved into the model's own texture.
        component->bindUniforms(buffer);
        {
            const nn::gfx::ColorTargetView* resolved = component->m_Ctrl->m_Target.m_Texture->m_Targets.get();
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            const nn::gfx::ColorTargetView* views[1] = {resolved};
            buffer.current().SetRenderTargets(resolved != nullptr, views, nullptr);
        }
        {
            nn::gfx::DescriptorSlot texture = colorTarget->getSlot();
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, m_Sampler.m_Slot);
        }
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_NoDepth);
        component->setTargetViewport(buffer);
        m_Shaders[1]->m_Program->Load(&buffer.current());
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP, 0, 4);
        drawn = true;
    }
    if (!drawn) {
        return;
    }
    // Back to the frame buffer.
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
        frame->setRenderTargets(buffer);
    }
    m_Renderer->clearDrawCache();
}

/**
 * Makes the colour and depth targets, the resolve shader, its sampler and constants, and the depth-stencil
 * states.
 */
ModelTranslucentRenderer::ModelTranslucentRenderer(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(util::BLEND_MODE_ALPHA)),
      m_Renderer(m_Manager->m_Renderer) {
    for (s32 phase = 0; phase < PHASE_COUNT; phase++) {
        m_Shaders[phase] = std::make_shared<Shader>("forward", "resolve_translucent");
        m_Shaders[phase]->addOption("phase", phase);
        m_Shaders[phase]->selectProgram();
    }
    m_DepthTarget = m_Manager->findDepthBuffer("full_d24s8");
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_Rasterizer;
    }
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthTestWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NoDepth,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_OPAQUE, 1, 0xf, false, &m_Finalizer);
}

ModelTranslucentRenderer::~ModelTranslucentRenderer() {}

/** Takes no events. */
bool ModelTranslucentRenderer::onEvent(s32 event, const void* arg) {
    return false;
}

}  // namespace gfx
