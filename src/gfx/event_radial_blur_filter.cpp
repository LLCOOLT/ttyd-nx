// gfx::EventRadialBlurFilter: a blur towards a point of the screen, turned on by the events.

#include "gfx/event_filters.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(EventRadialBlurFilter, m_Sampler) == 0x648, "");
static_assert(offsetof(EventRadialBlurFilter, m_UniformBuffer) == 0x6f0, "");
static_assert(offsetof(EventRadialBlurFilter, m_CenterX) == 0x790, "");

EventRadialBlurFilter::~EventRadialBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

/** EVENT_RESET_SCRIPT_SETTINGS resets the parameters and hides the filter. */
bool EventRadialBlurFilter::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        resetParams();
        setHiddenByParams(true);
    }
    return event == Renderer::EVENT_RESET_SCRIPT_SETTINGS;
}

/** Hides the filter when reading; nothing is exchanged. */
void EventRadialBlurFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        setHiddenByParams(true);
    }
}
/** Writes the parameters to the constants. */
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

EventRadialBlurFilter::EventRadialBlurFilter(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(util::BLEND_MODE_ALPHA)),
      reserved_618(nullptr) {
    resetParams();
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Shader = std::make_shared<Shader>("filter", "event_radialblur");
    m_Shader->selectProgram();
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_Target = m_Manager->findColorBuffer("full_r11g11b10");
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.zero();
}

/** Blurs the screen towards the centre and copies it back. */
void EventRadialBlurFilter::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::DepthStencilView* depthTarget = nullptr;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
        DepthBuffer* shared = frame->m_SharedDepth;
        DepthBuffer* depth = frame->m_Depth.get();
        if (shared != nullptr) {
            depth = shared;
        }
        depthTarget = depth->m_Targets.get();
    }
    {
        const nn::gfx::ColorTargetView* colorTarget = m_Target->m_Targets.get();
        buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
        m_Manager->setScreenViewport(buffer);
        m_CopyShader->m_Program->Load(&buffer.current());
        nn::gfx::DescriptorSlot sourceSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, sourceSlot, m_SamplerSlot);
    }
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
    m_Manager->setScreenViewport(buffer);
    m_Shader->m_Program->Load(&buffer.current());
    nn::gfx::DescriptorSlot targetSlot = m_Target->getSlot();
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = m_UniformBuffer.gpuAddress();
    size_t size = m_UniformBuffer.m_Size;
    buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, size);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, targetSlot, m_SamplerSlot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace gfx
