// gfx::EventFeedbackBlurFilter: a blur the events turn on, made by mixing each frame with the ones before it.

#include <algorithm>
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

EventFeedbackBlurFilter::EventFeedbackBlurFilter(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(util::BLEND_MODE_ALPHA)) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Shader = std::make_shared<Shader>("filter", "event_feedbackblur");
    m_Shader->selectProgram();
    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.zero();
    m_Capture = m_Manager->findColorBuffer("capture_r10g10b10a2");
}

EventFeedbackBlurFilter::~EventFeedbackBlurFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
}

/** Follows the screen size and, while the blur runs, writes its strength. */
void EventFeedbackBlurFilter::calc() {
    ScreenSpaceObj::calc();
    if (!m_IsActive || !m_IsCaptured) {
        return;
    }
    m_UniformBuffer.m_Current ^= 1;
    f32 rate;
    if (m_Msec == 0) {
        rate = 160.0f / 255.0f;
    } else {
        m_Elapsed += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 16.666666f;
        f32 t = m_Elapsed / m_Msec;
        t = t < 0.0f ? 0.0f : std::min(t, 1.0f);
        if (m_Mode == MODE_ONCE) {
            rate = 1.0f - t;
        } else {
            rate = (1.0f - std::pow(t, 8.0f)) * 0.8f;
        }
    }
    Params* params = static_cast<Params*>(m_UniformBuffer.m_Buffers[m_UniformBuffer.m_Current].m_Buffer.Map());
    params->m_Rate = rate;
    m_UniformBuffer.unmap();
}

/** Blends the last capture over the frame, then captures the frame. */
void EventFeedbackBlurFilter::draw(CommandBuffer& buffer) {
    if (!m_IsActive) {
        return;
    }
    if (m_IsCaptured) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT |
                                                         NVN_BARRIER_INVALIDATE_SHADER_BIT);
        std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
        m_Manager->setScreenViewport(buffer);
        m_Shader->m_Program->Load(&buffer.current());
        nn::gfx::DescriptorSlot captureSlot = m_Capture->getSlot();
        s32 idx = buffer.m_Current;
        nn::gfx::GpuAddress gpuAddr = m_UniformBuffer.gpuAddress();
        buffer.m_Buffers[idx].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, gpuAddr, m_UniformBuffer.m_Size);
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

/** Takes no events. */
bool EventFeedbackBlurFilter::onEvent(s32 event, const void* arg) {
    return false;
}

/** Stops the blur and hides the filter when reading. */
void EventFeedbackBlurFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_IsActive = false;
        setHiddenByParams(true);
    }
}

}  // namespace gfx
