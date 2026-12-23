// gfx::filters::Fxaa, the anti-aliasing pass (see include/gfx/script_targets.h).

#include "gfx/manager.h"
#include "gfx/script_targets.h"

#include "gfx/frame_buffer.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

namespace gfx {
namespace filters {

namespace {

/** The constant buffer of the pass (0x30 bytes, the size bound in draw). */
struct FxaaParams {
    f32 m_TexelSize[4];    // 0x00: x and y
    f32 m_LumaWeights[4];  // 0x10: r, g and b
    f32 m_Sepia[4];        // 0x20: the colour, then its alpha
};

}  // namespace

namespace {

/**
 * Writes the constants of the pass into `params`, for a screen whose texel is `texelWidth` x `texelHeight`
 * (the reciprocals of its size).
 */
inline void WriteFxaaParams(FxaaParams* params, const Fxaa* fxaa, f32 texelWidth, f32 texelHeight) {
    params->m_TexelSize[0] = texelWidth * fxaa->m_TexelScaleX;
    params->m_TexelSize[1] = texelHeight * fxaa->m_TexelScaleY;
    params->m_TexelSize[2] = 0.0f;
    params->m_TexelSize[3] = 0.0f;
    bool bt709 = fxaa->m_UsesBt709Luma;
    f32 lumaR = bt709 ? 0.2126f : 0.299f;
    f32 lumaG = bt709 ? 0.7152f : 0.587f;
    f32 lumaB = bt709 ? 0.0722f : 0.114f;
    params->m_LumaWeights[0] = lumaR;
    params->m_LumaWeights[1] = lumaG;
    params->m_LumaWeights[2] = lumaB;
    params->m_Sepia[0] = fxaa->m_SepiaColor._v[0];
    params->m_Sepia[1] = fxaa->m_SepiaColor._v[1];
    params->m_Sepia[2] = fxaa->m_SepiaColor._v[2];
    params->m_Sepia[3] = fxaa->m_SepiaAlpha;
}

}  // namespace

Fxaa::Fxaa(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Shaders[0] = std::make_shared<Shader>("aa", "fxaa");
    m_Shaders[0]->addOption("early_exit", 1);
    m_Shaders[0]->addOption("use_sepia", 0);
    m_Shaders[0]->selectProgram();
    m_Shaders[1] = std::make_shared<Shader>("aa", "fxaa");
    m_Shaders[1]->addOption("early_exit", 1);
    m_Shaders[1]->addOption("use_sepia", 1);
    m_Shaders[1]->selectProgram();
    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(FxaaParams));
    f32 texelWidth = 1.0f / static_cast<f32>(m_Manager->m_Width);
    f32 texelHeight = 1.0f / static_cast<f32>(m_Manager->m_Height);
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        WriteFxaaParams(static_cast<FxaaParams*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map()), this,
                        texelWidth, texelHeight);
        m_Uniform.unmap();
        // Maps the current buffer and switches after writing (UniformBuffer::map switches first).
        m_Uniform.m_Current ^= 1;
    }
    nn::gfx::Device* device = &m_Manager->m_Device;
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
}

Fxaa::~Fxaa() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_Uniform.finalize();
}

/** Smooths the edges of the finished scene frame. A second shader is used while the sepia effect is on. */
void Fxaa::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> target = m_Manager->m_SceneFrameBuffer;
        target->setRenderTargets(buffer);
    }
    m_Manager->setSceneViewport(buffer);
    m_Shaders[m_SepiaAlpha != 0.0f ? 1 : 0]->m_Program->Load(&buffer.current());
    {
        nn::gfx::GpuAddress address;
        s32 current = buffer.m_Current;
        m_Uniform.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(FxaaParams));
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(FxaaParams));
    }
    // The pass reads the colour it renders into: the scene frame buffer's first colour slot
    // (the buffer is read and written in place; it holds the sRGB-encoded 1920x1080 frame).
    // The first read spells out FrameBuffer::getColorSlot(0) (its colour buffer's slot) where the
    // second calls it: the call is threaded over the temporary's release, the open body is not.
    nn::gfx::DescriptorSlot source = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Colors[0]->getSlot();
    source = std::shared_ptr<FrameBuffer>(m_Manager->m_SceneFrameBuffer)->getColorSlot(0);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_SamplerSlot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

/** Writes the next constant buffer: the texel size of the screen, the luma weights and the sepia colour. */
void Fxaa::calc() {
    ScreenSpaceObj::calc();
    m_Uniform.m_Current ^= 1;
    Manager* manager = m_Manager;
    bool is3840Wide = manager->m_Width == 3840;
    bool is2160High = manager->m_Height == 2160;
    bool docked = manager->m_IsDocked;
    bool is4k = is3840Wide && is2160High;
    FxaaParams* params = static_cast<FxaaParams*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    params->m_TexelSize[0] = (is4k ? 1.0f / 3840.0f : (docked ? 1.0f / 1920.0f : 1.0f / 1280.0f)) * m_TexelScaleX;
    params->m_TexelSize[1] = (is4k ? 1.0f / 2160.0f : (docked ? 1.0f / 1080.0f : 1.0f / 720.0f)) * m_TexelScaleY;
    bool bt709 = m_UsesBt709Luma;
    f32 lumaR = bt709 ? 0.2126f : 0.299f;
    f32 lumaG = bt709 ? 0.7152f : 0.587f;
    f32 lumaB = bt709 ? 0.0722f : 0.114f;
    params->m_LumaWeights[0] = lumaR;
    params->m_LumaWeights[1] = lumaG;
    params->m_LumaWeights[2] = lumaB;
    params->m_Sepia[0] = m_SepiaColor._v[0];
    params->m_Sepia[1] = m_SepiaColor._v[1];
    params->m_Sepia[2] = m_SepiaColor._v[2];
    params->m_Sepia[3] = m_SepiaAlpha;
    m_Uniform.unmap();
}

}  // namespace filters
}  // namespace gfx
