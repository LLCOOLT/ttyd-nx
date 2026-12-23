// gfx::ColorMetalEffectRenderer.
//
// Lambda numbers: draw's filter and sort function are $_0-$_1 and the constructor's samplers
// $_2-$_3, so the constructor
// comes after draw here.

#include "gfx/color_metal_effect_renderer.h"

#include <algorithm>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"

namespace gfx {

static_assert(offsetof(ColorMetalEffectRenderer, m_Scene) == 0x598, "");
static_assert(offsetof(ColorMetalEffectRenderer, m_LutSampler) == 0x5b0, "");
static_assert(offsetof(ColorMetalEffectRenderer, m_Constants) == 0x6b8, "");
static_assert(offsetof(ColorMetalEffectRenderer, m_FrameRate) == 0x760, "");

// 0x71003aac34
void ColorMetalEffectRenderer::calc() {
    if (!m_RainbowLut.IsValid()) {
        m_RainbowLut = m_Manager->m_TextureLibrary->findTexture(0, "Cmn_Lut_Rainbow");
    }
    if (!m_MetallicNormal.IsValid()) {
        m_MetallicNormal = m_Manager->m_TextureLibrary->findTexture(0, "Cmn_Metallic_NM");
    }
    f32 time = m_Time + m_FrameRate->m_FrameRate * 2.5f;
    if (time >= 60.0f) {
        time -= 60.0f;
    }
    m_Time = time;
    Constants* constants = m_Constants.map<Constants>();
    if (constants == nullptr) {
        return;
    }
    constants->m_Scroll = std::min(std::max(time / 60.0f, 0.0f), 1.0f);
    m_Constants.unmap();
}

// Draws the scene's colour-metal elements into the frame buffer, nearest first, with the rainbow and metallic
// textures. Nothing is drawn until both textures are loaded.
// 0x71003aad58
void ColorMetalEffectRenderer::draw(CommandBuffer& buffer) {
    if (!m_RainbowLut.IsValid() || !m_MetallicNormal.IsValid()) {
        return;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == SHADER_TYPE; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count <= 0) {
        return;
    }
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setRenderTargets(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    buffer.current().SetTextureAndSampler(0xe, nn::gfx::ShaderStage_Pixel, m_RainbowLut, m_LutSampler.m_Slot);
    buffer.current().SetTextureAndSampler(0xf, nn::gfx::ShaderStage_Pixel, m_MetallicNormal, m_NormalSampler.m_Slot);
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_Constants.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    }
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, 0, 0xf);
}

// 0x71003aa730
ColorMetalEffectRenderer::ColorMetalEffectRenderer(Manager& manager) : RenderObj(manager) {
    m_LutSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    m_NormalSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();
}

// 0x71003aaa54 (the deleting destructor is 0x71003aab30)
ColorMetalEffectRenderer::~ColorMetalEffectRenderer() {
    m_Constants.finalize();
    m_LutSampler.finalize();
    m_NormalSampler.finalize();
}

bool ColorMetalEffectRenderer::destroy() {
    return true;
}

}  // namespace gfx
