// gfx::MaskedModelRenderer: draws models where others have set a mask. Keep the functions in this order: the
// names of the file's lambdas are numbered by it.

#include "gfx/masked_model_renderer.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(MaskedModelRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MaskedModelRenderer, m_MaskWrite) == 0x5c0, "");
static_assert(offsetof(MaskedModelRenderer, m_MaskClear) == 0x5f8, "");

/** Binds the camera's constants to slot 2 of the vertex and pixel stages. */
static void BindCamera(CommandBuffer& buffer, Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& cmd = buffer.current();
    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
}

/** Forgets what the draw thread bound last, so that the next draws bind their states again. */
static void ResetDrawCache(Manager* manager) {
    Renderer* renderer = manager->m_Renderer;
    renderer->m_DrawCaches[renderer->m_Manager->getDrawThreadIndex()] = {};
}

/**
 * The elements of RENDER_CATEGORY_EFFECT_MASK mark the stencil, those of RENDER_CATEGORY_MASKED_MODEL draw
 * where it is marked, and the mask is cleared again.
 */
void MaskedModelRenderer::draw(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 maskCount = elements->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_EFFECT_MASK; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; });
    if (maskCount > 0) {
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        BindCamera(buffer, m_Camera);
        ResetDrawCache(m_Manager);
        buffer.current().SetDepthStencilState(&m_MaskWrite);
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_SHADOW);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
    }
    s32 maskedCount = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_MASKED_MODEL; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; });
    if (maskedCount > 0) {
        BindCamera(buffer, m_Camera);
        ResetDrawCache(m_Manager);
        buffer.current().SetDepthStencilState(&m_MaskTest);
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_AUTO);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }
    if (maskCount > 0) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        BindCamera(buffer, m_Camera);
        ResetDrawCache(m_Manager);
        buffer.current().SetDepthStencilState(&m_MaskClear);
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_SHADOW);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
    }
}

MaskedModelRenderer::MaskedModelRenderer(Manager& manager) : RenderObj(manager) {
    util::InitializeDepthStencilState(&m_MaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_MaskTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        front.SetStencilRef(1);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_MaskClear, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
}

MaskedModelRenderer::~MaskedModelRenderer() {
    Manager* manager = g_Manager;
    m_MaskWrite.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_MaskTest.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_MaskClear.Finalize(&manager->m_Device);
}

/** Has nothing to update. */
void MaskedModelRenderer::calc() {}

/** Nothing to wait for: the caller may delete the object at once. */
bool MaskedModelRenderer::destroy() {
    return true;
}

}  // namespace gfx
