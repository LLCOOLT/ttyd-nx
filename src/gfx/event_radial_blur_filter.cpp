// gfx::EventRadialBlurFilter.

#include "gfx/event_filters.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"

namespace gfx {

static_assert(offsetof(EventRadialBlurFilter, m_Sampler) == 0x648, "");
static_assert(offsetof(EventRadialBlurFilter, m_UniformBuffer) == 0x6f0, "");
static_assert(offsetof(EventRadialBlurFilter, m_CenterX) == 0x790, "");

// 0x710094974c
EventRadialBlurFilter::~EventRadialBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

// 0x7100949da4
bool EventRadialBlurFilter::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        resetParams();
        setHiddenByParams(true);
    }
    return event == 1;
}

// 0x7100949de8
void EventRadialBlurFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        setHiddenByParams(true);
    }
}
// 0x71009498ac
void EventRadialBlurFilter::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_UniformBuffer.map<Params>();
    params->m_CenterX = m_CenterX;
    params->m_CenterY = m_CenterY;
    params->m_Radius = m_Radius;
    params->m_Alpha = m_Alpha;
    params->m_Sampling = m_Sampling;
    m_UniformBuffer.unmap();
}

// 0x71009493dc
EventRadialBlurFilter::EventRadialBlurFilter(Manager& manager)
    : ScreenSpaceObj(manager, {1, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_LessEqual, false}),
      m_Target(nullptr) {
    resetParams();
    m_Shader = std::make_shared<Shader>("filter", "event_radialblur");
    m_Shader->selectProgram();
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(&m_Manager->m_Device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    m_Target = m_Manager->findColorBuffer("full_r11g11b10");
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.zero();
}

// 0x7100949964
void EventRadialBlurFilter::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::DepthStencilView* depthTarget = nullptr;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
        DepthBuffer* depth = frame->m_Depth.get();
        if (frame->m_SharedDepth != nullptr) {
            depth = frame->m_SharedDepth;
        }
        depthTarget = depth->m_Targets.get();
    }
    const nn::gfx::ColorTargetView* colorTarget = m_Target->m_Targets.get();
    buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
    m_Manager->setScreenViewport(buffer);
    m_CopyShader->load(buffer.current());
    nn::gfx::DescriptorSlot sourceSlot =
        std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Colors[0]->getSlot();
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, sourceSlot, m_SamplerSlot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
    m_Manager->setScreenViewport(buffer);
    m_Shader->load(buffer.current());
    nn::gfx::DescriptorSlot targetSlot = m_Target->getSlot();
    nn::gfx::GpuAddress address = m_UniformBuffer.gpuAddress();
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_UniformBuffer.m_Size);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, targetSlot, m_SamplerSlot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace gfx
