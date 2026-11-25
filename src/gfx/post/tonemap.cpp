// gfx::post::Tonemap.

#include "gfx/post/tonemap.h"

#include <cmath>

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {
namespace post {

// Stays U: identical but for the register of the flushed buffer (x20 here, x19 in main).
void Tonemap::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_ParamBuffer.map<Params>();
    f32 maxBrightness = m_Curve.m_MaxBrightness;
    f32 contrast = m_Curve.m_Contrast;
    f32 linearStart = m_Curve.m_LinearSectionStart;
    f32 linearLength = m_Curve.m_LinearSectionLength;
    f32 blackTightness = m_Curve.m_BlackTightness;
    f32 blackPedestal = m_Curve.m_BlackPedestal;
    params->m_MaxBrightness = maxBrightness;
    params->m_Contrast = contrast;
    params->m_LinearStart = linearStart;
    params->m_BlackTightness = blackTightness;
    params->m_BlackPedestal = blackPedestal;
    f32 linearRange = (maxBrightness - linearStart) * linearLength / contrast;
    f32 linearEnd = linearStart + linearRange;
    f32 shoulderStart = linearStart + contrast * linearRange;
    params->m_LinearEnd = linearEnd;
    f32 shoulderRange = maxBrightness - shoulderStart;
    params->m_ShoulderRange = shoulderRange;
    params->m_ShoulderScale = -(contrast * maxBrightness / shoulderRange) / maxBrightness;
    params->m_Exponent = m_Curve.m_Exponent;
    params->m_VignetteRadius = m_Vignette.m_Type == 0 ? m_Vignette.m_Radius : m_Vignette.m_Falloff;
    params->m_VignetteSoftness = m_Vignette.m_Softness;
    params->m_VignetteAspect = m_Vignette.m_IsEllipse ? 1.0f : 0.5625f;
    params->m_DitherIntensity = m_Vignette.m_DitherIntensity;
    m_ParamBuffer.unmap();
}

// Stays U: main copies the slot lookup into both paths of the shared pointer's null test (as if
// getSlot were still a call when the branches were threaded), and selects the two shader arrays'
// elements with the operands exchanged.
void Tonemap::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, 0x34);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, 0x34);
    }
    m_Manager->setSharedFrameBufferView(buffer);
    s32 variant = m_Vignette.m_IsVisible ? (m_Vignette.m_Type != 0 ? 2 : 1) : 0;
    const std::shared_ptr<Shader>& shader =
        std::fabs(m_Curve.m_Exponent - 1.0f) < 0.001f ? m_LinearShaders[variant] : m_CurveShaders[variant];
    shader->load(buffer.current());
    nn::gfx::DescriptorSlot slot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->m_Colors[0]->getSlot();
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

void Tonemap::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Curve.m_MaxBrightness = 1.0f;
        m_Curve.m_Contrast = 1.0f;
        m_Curve.m_LinearSectionStart = 0.22f;
        m_Curve.m_LinearSectionLength = 0.4f;
        m_Curve.m_BlackTightness = 1.33f;
        m_Curve.m_BlackPedestal = 0.0f;
        m_Curve.m_Exponent = 1.0f;
        m_Vignette = Vignette();
    }
    archive.pushPrefix("tonemap");
    archive.pushPrefix("triple");
    Curve& curve = m_Curve;
    archive.exchange("maxBrightness", &curve.m_MaxBrightness, curve.m_MaxBrightness);
    archive.exchange("contrast", &curve.m_Contrast, curve.m_Contrast);
    archive.exchange("linearSectionStart", &curve.m_LinearSectionStart, curve.m_LinearSectionStart);
    archive.exchange("linearSectionLength", &curve.m_LinearSectionLength, curve.m_LinearSectionLength);
    archive.exchange("blackTightness", &curve.m_BlackTightness, curve.m_BlackTightness);
    archive.exchange("blackPedestal", &curve.m_BlackPedestal, curve.m_BlackPedestal);
    archive.exchange("exponent", &curve.m_Exponent, curve.m_Exponent);
    archive.popPrefix();
    archive.popPrefix();
    archive.pushPrefix("vignette");
    Vignette& vignette = m_Vignette;
    archive.exchange("visible", &vignette.m_IsVisible, vignette.m_IsVisible);
    archive.exchange("type", &vignette.m_Type, vignette.m_Type);
    archive.exchange("ellipse", &vignette.m_IsEllipse, vignette.m_IsEllipse);
    archive.exchange("radius", &vignette.m_Radius, vignette.m_Radius);
    archive.exchange("softness", &vignette.m_Softness, vignette.m_Softness);
    archive.exchange("falloff", &vignette.m_Falloff, vignette.m_Falloff);
    archive.exchange("ditherIntensity", &vignette.m_DitherIntensity, vignette.m_DitherIntensity);
    archive.popPrefix();
}

}  // namespace post
}  // namespace gfx
