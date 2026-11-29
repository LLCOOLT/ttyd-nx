// gfx::filters::Fxaa, the anti-aliasing pass (see include/gfx/script_targets.h).

#include "gfx/manager.h"
#include "gfx/script_targets.h"

#include "gfx/frame_buffer.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

namespace gfx {
namespace filters {

namespace {

// The constant buffer of the pass (0x30 bytes, the size bound in draw).
struct FxaaParams {
    f32 m_TexelSize[4];    // 0x00: x and y
    f32 m_LumaWeights[4];  // 0x10: r, g and b
    f32 m_Sepia[4];        // 0x20: the colour, then its alpha
};

}  // namespace

namespace {

// Writes the constants of the pass for a `width` x `height` screen into `params`.
inline void WriteFxaaParams(FxaaParams* params, const Fxaa* fxaa, f32 width, f32 height) {
    params->m_TexelSize[0] = 1.0f / width * fxaa->m_TexelScaleX;
    params->m_TexelSize[1] = 1.0f / height * fxaa->m_TexelScaleY;
    bool bt709 = fxaa->m_UsesBt709Luma;
    params->m_LumaWeights[0] = bt709 ? 0.2126f : 0.299f;
    params->m_LumaWeights[1] = bt709 ? 0.7152f : 0.587f;
    params->m_LumaWeights[2] = bt709 ? 0.0722f : 0.114f;
    params->m_Sepia[0] = fxaa->m_SepiaColor.x;
    params->m_Sepia[1] = fxaa->m_SepiaColor.y;
    params->m_Sepia[2] = fxaa->m_SepiaColor.z;
    params->m_Sepia[3] = fxaa->m_SepiaAlpha;
}

}  // namespace

// 0x7100255490
Fxaa::Fxaa(Manager& manager)
    : ScreenSpaceObj(manager, {2, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_TexelScaleX = 1.0f;
    m_TexelScaleY = 1.0f;
    m_SepiaColor = {1.3f, 1.0f, 0.65f};
    m_SepiaAlpha = 0.0f;
    m_Shaders[0] = std::make_shared<Shader>("aa", "fxaa");
    m_Shaders[0]->addOption("early_exit", 1);
    m_Shaders[0]->addOption("use_sepia", 0);
    m_Shaders[0]->selectProgram();
    m_Shaders[1] = std::make_shared<Shader>("aa", "fxaa");
    m_Shaders[1]->addOption("early_exit", 1);
    m_Shaders[1]->addOption("use_sepia", 1);
    m_Shaders[1]->selectProgram();
    m_Uniform.initialize(m_Manager->m_BufferMemory, sizeof(FxaaParams));
    f32 width = static_cast<f32>(m_Manager->m_Width);
    f32 height = static_cast<f32>(m_Manager->m_Height);
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        WriteFxaaParams(m_Uniform.map<FxaaParams>(), this, width, height);
        m_Uniform.unmap();
    }
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(&m_Manager->m_Device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
}

// 0x710025595c
Fxaa::~Fxaa() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_Uniform.finalize();
}

// 0x7100255c70
void Fxaa::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.current().GetNvnCommandBuffer(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> target = m_Manager->m_SceneFrameBuffer;
        target->setRenderTargets(buffer);
    }
    m_Manager->setSceneViewport(buffer);
    m_Shaders[m_SepiaAlpha != 0.0f ? 1 : 0]->load(buffer.current());
    nn::gfx::GpuAddress address;
    m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Pixel, address, sizeof(FxaaParams));
    buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(FxaaParams));
    nn::gfx::DescriptorSlot source;
    {
        std::shared_ptr<FrameBuffer> shared = m_Manager->m_SharedFrameBuffer;
        source = shared->m_Colors[0]->getSlot();
    }
    {
        // TODO: main reads the scene frame buffer's first colour slot again here and keeps the
        // shared one's when the scene's is invalid; the exact choice is not checked.
        std::shared_ptr<FrameBuffer> scene = m_Manager->m_SceneFrameBuffer;
        (void)scene;
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_SamplerSlot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.current().GetNvnCommandBuffer(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x7100255ab4
void Fxaa::calc() {
    ScreenSpaceObj::calc();
    m_Uniform.m_Current ^= 1;
    Manager* manager = m_Manager;
    bool is3840Wide = manager->m_Width == 3840;
    bool is2160High = manager->m_Height == 2160;
    bool docked = manager->m_IsDocked;
    bool is4k = is3840Wide && is2160High;
    FxaaParams* params = static_cast<FxaaParams*>(m_Uniform.m_Buffers[m_Uniform.m_Current].Map());
    params->m_TexelSize[0] = (is4k ? 1.0f / 3840.0f : (docked ? 1.0f / 1920.0f : 1.0f / 1280.0f)) * m_TexelScaleX;
    params->m_TexelSize[1] = (is4k ? 1.0f / 2160.0f : (docked ? 1.0f / 1080.0f : 1.0f / 720.0f)) * m_TexelScaleY;
    bool bt709 = m_UsesBt709Luma;
    f32 lumaR = bt709 ? 0.2126f : 0.299f;
    f32 lumaG = bt709 ? 0.7152f : 0.587f;
    f32 lumaB = bt709 ? 0.0722f : 0.114f;
    params->m_LumaWeights[0] = lumaR;
    params->m_LumaWeights[1] = lumaG;
    params->m_LumaWeights[2] = lumaB;
    params->m_Sepia[0] = m_SepiaColor.x;
    params->m_Sepia[1] = m_SepiaColor.y;
    params->m_Sepia[2] = m_SepiaColor.z;
    params->m_Sepia[3] = m_SepiaAlpha;
    m_Uniform.unmap();
}

}  // namespace filters
}  // namespace gfx
