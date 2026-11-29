// gfx::EventFeedbackBlurFilter.

#include <cmath>

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/script_targets.h"
#include "nn/gfx/gfx_Nvn.h"
#include "sys/time/manager.h"

namespace gfx {

static_assert(offsetof(EventFeedbackBlurFilter, m_Sampler) == 0x638, "");
static_assert(offsetof(EventFeedbackBlurFilter, m_Capture) == 0x6b0, "");
static_assert(offsetof(EventFeedbackBlurFilter, m_UniformBuffer) == 0x6b8, "");
static_assert(offsetof(EventFeedbackBlurFilter, m_Msec) == 0x758, "");

// 0x7100950924
EventFeedbackBlurFilter::EventFeedbackBlurFilter(Manager& manager)
    : ScreenSpaceObj(manager, {1, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Shader = std::make_shared<Shader>("filter", "event_feedbackblur");
    m_Shader->selectProgram();
    {
        nn::gfx::SamplerInfo info;
        info.SetDefault();
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.zero();
    m_Capture = m_Manager->findColorBuffer("capture_r10g10b10a2");
}

// 0x7100950bdc
EventFeedbackBlurFilter::~EventFeedbackBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

// 0x7100950cf0
void EventFeedbackBlurFilter::calc() {
    ScreenSpaceObj::calc();
    if (!m_IsActive || !m_IsCaptured) {
        return;
    }
    f32 rate;
    if (m_Msec == 0) {
        rate = 0.627f;
    } else {
        m_Elapsed += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 16.666666f;
        f32 t = m_Elapsed / m_Msec;
        t = t < 0.0f ? 0.0f : std::fmin(t, 1.0f);
        if (m_Mode == MODE_ONCE) {
            rate = 1.0f - t;
        } else {
            rate = (1.0f - std::pow(t, 8.0f)) * 0.8f;
        }
    }
    // The current buffer is swapped before the strength's checks (map() swaps it first).
    Params* params = m_UniformBuffer.map<Params>();
    params->m_Rate = rate;
    m_UniformBuffer.unmap();
}

// 0x7100950e44
void EventFeedbackBlurFilter::draw(CommandBuffer& buffer) {
    if (!m_IsActive) {
        return;
    }
    if (m_IsCaptured) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                                         NVN_BARRIER_INVALIDATE_SHADER_BIT);
        {
            // FrameBuffer::setRenderTargets, inlined.
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
            buffer.current().SetRenderTargets(frame->m_ColorCount, frame->m_ColorTargets,
                                              FrameBuffer::SelectDepthTarget(frame->m_Depth.get(), frame->m_SharedDepth));
        }
        m_Manager->setScreenViewport(buffer);
        m_Shader->load(buffer.current());
        nn::gfx::DescriptorSlot captureSlot = m_Capture->getSlot();
        {
            nn::gfx::GpuAddress address;
            m_UniformBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_UniformBuffer.m_Size);
        }
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, captureSlot, m_SamplerSlot);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
    if (m_IsStarting) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                                         NVN_BARRIER_INVALIDATE_SHADER_BIT);
        // Copies the frame into the capture.
        nn::gfx::TextureCopyRegion srcRegion;
        srcRegion.SetDefault();
        srcRegion.SetWidth(std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Width);
        srcRegion.SetHeight(std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Height);
        nn::gfx::TextureCopyRegion dstRegion;
        dstRegion.SetDefault();
        dstRegion.SetWidth(m_Capture->m_Info->GetWidth());
        dstRegion.SetHeight(m_Capture->m_Info->GetHeight());
        buffer.current().BlitImage(m_Capture->m_Texture.get(), dstRegion,
                                   std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Colors[0]->m_Texture.get(),
                                   srcRegion, 1);
        if (m_Mode == MODE_ONCE) {
            m_IsStarting = false;
        }
        m_IsCaptured = true;
    }
}

// 0x710095125c
bool EventFeedbackBlurFilter::onEvent(s32 event, const void* arg) {
    return false;
}

// 0x7100951264
void EventFeedbackBlurFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_IsActive = false;
        setHiddenByParams(true);
    }
}

}  // namespace gfx
