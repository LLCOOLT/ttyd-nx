// gfx::EventMonitorFilter.
//
// Lambda numbers: main numbers _drawStencil's element filter $_0 and the constructor's state
// lambdas $_1-$_3, so the
// constructor comes after _drawStencil here.

#include "gfx/event_filters.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/env_obj.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "script/game.h"
#include "sys/time/manager.h"

namespace gfx {

static_assert(offsetof(EventMonitorFilter, m_Scene) == 0x618, "");
static_assert(offsetof(EventMonitorFilter, m_UniformBuffer) == 0x6d0, "");
static_assert(offsetof(EventMonitorFilter, m_HistorySampler) == 0x780, "");
static_assert(offsetof(EventMonitorFilter, m_CopyBlend) == 0x880, "");
static_assert(offsetof(EventMonitorFilter, m_StencilClear) == 0x8e0, "");

namespace {

inline void SetTargetViewport(Manager* manager, CommandBuffer& buffer, ColorBuffer* target) {
    nn::gfx::ViewportScissorState& state = manager->m_ViewportStates[manager->getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    f32 w = static_cast<f32>(target->m_Width);
    f32 h = static_cast<f32>(target->m_Height);
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = w;
    data->viewport[3] = h;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = static_cast<s32>(w);
    data->scissor[3] = static_cast<s32>(h);
    buffer.current().SetViewportScissorState(&state);
}

}  // namespace

// 0x7100947bf0
void EventMonitorFilter::_drawStencil(CommandBuffer& buffer) {
    if (!m_IsHdrPass || m_Scene == nullptr) {
        return;
    }
    m_Scene->m_ElementManager->pickup([](const element::Element* e) { return e->m_ShaderType == 13; }, 0);
    m_Manager->setScreenViewport(buffer);
    buffer.current().SetBlendState(&m_CopyBlend);
    buffer.current().SetDepthStencilState(&m_StencilWrite);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    m_Scene->m_ElementManager->drawPicked(buffer, 0, 0x25);
}

// 0x7100947bf0
void EventMonitorFilter::draw(CommandBuffer& buffer) {
    if ((m_Manager->m_StartupMask & 8) == 0) {
        return;
    }

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        const nn::gfx::ColorTargetView* srcTarget = m_Source->m_Targets.get();
        buffer.current().SetRenderTargets(1, &srcTarget, nullptr);
        SetTargetViewport(m_Manager, buffer, m_Source);
        m_CopyShader->load(buffer.current());
        std::shared_ptr<FrameBuffer> fb = m_IsHdrPass ? m_Manager->m_FrameBuffer : m_Manager->m_SceneFrameBuffer;
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, fb->m_Colors[0]->getSlot(),
                                              m_SamplerSlot);
        buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    bool drewStencil = false;
    if (m_IsHdrPass && m_Scene != nullptr) {
        _drawStencil(buffer);
        drewStencil = true;
        buffer.current().SetDepthStencilState(&m_StencilTest);
    }

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> fb = m_IsHdrPass ? m_Manager->m_FrameBuffer : m_Manager->m_SceneFrameBuffer;
        fb->setRenderTargets(buffer);
    }
    SetTargetViewport(m_Manager, buffer, m_Source);
    m_Shader->load(buffer.current());
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);

    nn::gfx::GpuAddress address = m_UniformBuffer.gpuAddress();
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_UniformBuffer.m_Size);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_Source->getSlot(), m_SamplerSlot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, m_Capture->getSlot(), m_SamplerSlot);

    if (EnvObj* env = m_Manager->m_Renderer->find<EnvObj>("Environment")) {
        nn::gfx::GpuAddress envAddr;
        env->m_Uniform.getGpuAddress(&envAddr);
        buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Vertex, envAddr, 0x1e0);
        buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Pixel, envAddr, 0x1e0);
        buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Compute, envAddr, 0x1e0);
        buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Geometry, envAddr, 0x1e0);
    }

    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    if (drewStencil) {
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        if (DepthBuffer* depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer()) {
            buffer.current().ClearDepthStencil(depth->m_Targets.get(), 0.0f, 0,
                                               nn::gfx::DepthStencilClearMode_Stencil, nullptr);
        }
        m_Manager->setScreenViewport(buffer);
        Camera* cam = static_cast<Camera*>(m_StencilSource);
        nn::gfx::GpuAddress camAddr;
        cam->m_Uniform.getGpuAddress(&camAddr);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, sizeof(Camera::Uniform));
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, sizeof(Camera::Uniform));
        std::memset(&m_Manager->m_Renderer->m_DrawCaches[m_Manager->getDrawThreadIndex()], 0,
                    sizeof(Renderer::DrawCache));
        buffer.current().SetDepthStencilState(&m_StencilClear);
        m_Scene->m_ElementManager->drawPicked(buffer, 4, 1);
    } else {
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
    buffer.current().SetDepthStencilState(&m_DepthStencil);

    if (!m_EnablesMotionBlur) {
        return;
    }

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::ColorTargetView* capTarget = m_Capture->m_Targets.get();
    buffer.current().SetRenderTargets(1, &capTarget, nullptr);
    SetTargetViewport(m_Manager, buffer, m_Capture);
    m_CopyShader->load(buffer.current());
    std::shared_ptr<FrameBuffer> fb = m_IsHdrPass ? m_Manager->m_FrameBuffer : m_Manager->m_SceneFrameBuffer;
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, fb->m_Colors[0]->getSlot(), m_SamplerSlot);
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    m_HasMotionBlurHistory = true;
}

// 0x7100947170
EventMonitorFilter::EventMonitorFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Shader = std::make_shared<Shader>("filter", "event_monitor");
    m_Shader->selectProgram();
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.zero();
    resetParams();
    m_Source = m_Manager->findColorBuffer("pre_hud");
    m_Capture = m_Manager->findColorBuffer("capture_r10g10b10a2");
    m_HasMotionBlurHistory = false;
    m_IsHdrPass = false;
    util::InitializeDepthStencilState(&m_StencilWrite, [](nn::gfx::DepthStencilStateInfo& info) {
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
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_StencilTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        front.SetStencilRef(1);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_StencilClear, [](nn::gfx::DepthStencilStateInfo& info) {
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
    util::InitializeBlendState(&m_CopyBlend, 0, 1, 0xf, false);
}

// 0x71009477dc
EventMonitorFilter::~EventMonitorFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_UniformBuffer.finalize();
    util::FinalizeBlendState(&m_CopyBlend);
    m_StencilClear.Finalize(&g_Manager->m_Device);
    m_StencilTest.Finalize(&g_Manager->m_Device);
    m_StencilWrite.Finalize(&g_Manager->m_Device);
}

// 0x71009479f0
void EventMonitorFilter::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_UniformBuffer.map<Params>();
    if (m_EnablesCromaticAberration) {
        params->m_CromaticAberration[0] = m_CromaticAberrationUR;
        params->m_CromaticAberration[1] = m_CromaticAberrationVR;
        params->m_CromaticAberration[2] = m_CromaticAberrationUB;
        params->m_CromaticAberration[3] = m_CromaticAberrationVB;
    } else {
        params->m_CromaticAberration[0] = 0.0f;
        params->m_CromaticAberration[1] = 0.0f;
        params->m_CromaticAberration[2] = 0.0f;
        params->m_CromaticAberration[3] = 0.0f;
    }
    params->m_SaturationScale = m_EnablesSaturation ? m_SaturationScale : 1.0f;
    params->m_ValueScale = m_EnablesValue ? m_ValueScale : 1.0f;
    if (m_EnablesMotionBlur) {
        params->m_MotionBlurAlpha = m_MotionBlurAlpha;
        params->m_MotionBlurAlpha = m_HasMotionBlurHistory ? params->m_MotionBlurAlpha : 0.0f;
    } else {
        params->m_MotionBlurAlpha = 0.0f;
    }
    if (m_EnablesScanline) {
        params->m_Scanline[0] = m_ScanlineAlpha;
        params->m_Scanline[1] = m_ScanlineCount;
        params->m_Scanline[2] = m_ScanlineSpeed;
    } else {
        params->m_Scanline[0] = 0.0f;
        params->m_Scanline[1] = 0.0f;
        params->m_Scanline[2] = 0.0f;
    }
    params->m_NoiseAlpha = m_EnablesNoise ? m_NoiseAlpha : 0.0f;
    params->m_ColorbarAlpha = m_EnablesColorbar ? m_ColorbarAlpha : 0.0f;
    if (m_EnablesScroll) {
        params->m_ScrollSpeed = m_ScrollSpeed;
        params->m_ScrollTime = m_ScrollTime;
        params->m_ScrollThreshold = m_ScrollThreshold;
    } else {
        params->m_ScrollSpeed = 0.0f;
        params->m_ScrollTime = 1.0f;
        params->m_ScrollThreshold = 0.0f;
    }
    params->m_CurveRate = m_EnablesCurve ? m_CurveRate : 0.0f;
    f32 elapsed = m_ScrollElapsed + sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 0.0167f;
    if (elapsed > 86400.0f) {
        elapsed -= 86400.0f;
    }
    m_ScrollElapsed = elapsed;
    params->m_ScrollElapsed = elapsed;
    m_UniformBuffer.unmap();
}

bool EventMonitorFilter::onEvent(s32 event, const void* arg) {
    return false;
}

void EventMonitorFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        setHiddenByParams(true);
        resetParams();
    }
}

}  // namespace gfx
