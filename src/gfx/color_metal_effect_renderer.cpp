// gfx::ColorMetalEffectRenderer: the metal effect of coloured shapes. Keep the functions in this order: the
// names of the file's lambdas are numbered by it.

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

/** Looks the textures up until they are found and advances the scroll. */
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

/**
 * Draws the scene's colour-metal elements into the frame buffer, nearest first, with the rainbow and metallic
 * textures. Nothing is drawn until both textures are loaded.
 */
void ColorMetalEffectRenderer::draw(CommandBuffer& buffer) {
    if (!m_RainbowLut.IsValid() || !m_MetallicNormal.IsValid()) {
        return;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_COLOR_METAL; },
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
    m_Scene->m_ElementManager->drawPicked(buffer, 0, MODEL_SHADER_COLOR_METAL);
}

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

ColorMetalEffectRenderer::~ColorMetalEffectRenderer() {
    m_Constants.finalize();
    m_LutSampler.finalize();
    m_NormalSampler.finalize();
}

/** Nothing to wait for: the caller may delete the object at once. */
bool ColorMetalEffectRenderer::destroy() {
    return true;
}

}  // namespace gfx
