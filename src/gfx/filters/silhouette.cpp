// gfx::filters::Silhouette: the outline of characters that stand behind something.

#include <cmath>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/filters/silhouette_resolver.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

namespace filters {

/**
 * Clears the resolver's target once per frame, before the first silhouette drawn to it (the same steps open
 * SilhouetteResolver::draw).
 */
static inline void ClearTarget(SilhouetteResolver* resolver, CommandBuffer& buffer) {
    if (!resolver->m_IsTargetCleared) {
        const nn::gfx::ColorTargetView* target = resolver->m_Target->m_Targets.get();
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        buffer.current().SetRenderTargets(1, &target, nullptr);
        u32 zero = 0;
        nvnCommandBufferClearColorui(buffer.currentNvn(), 0, &zero, 1);
        const nn::gfx::ColorTargetView* nullTarget = nullptr;
        buffer.current().SetRenderTargets(1, &nullTarget, nullptr);
        resolver->m_IsTargetCleared = true;
    }
}

/** Hands a view to the renderer for the elements collected as `type`. */
static inline void SetRendererView(Renderer& renderer, s64 type, const cam::RenderView& view) {
    renderer.m_Views[type] = view;
}

/** Marks where the characters are hidden in the stencil and paints the silhouettes there. */
void Silhouette::draw(CommandBuffer& buffer) {
    if (m_Manager->m_Renderer->m_DisablePlayerSil) {
        return;
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
    m_Manager->setScreenViewport(buffer);

    if (m_HiddenMaskFlag != 0) {
        s32 picked = m_Scene->m_ElementManager->pickup(
            [this](const element::Element* e) { return m_HiddenMaskFlag == e->m_RenderCategory; }, 0);
        if (picked == 0) {
            return;
        }
        nn::gfx::GpuAddress camAddr;
        m_Camera->m_Uniform.getGpuAddress(&camAddr);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, sizeof(Camera::Uniform));
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, sizeof(Camera::Uniform));
        buffer.current().SetBlendState(&m_Blend2);
        buffer.current().SetDepthStencilState(&m_MaskWrite);
        SetRendererView(*m_Manager->m_Renderer, m_CollectType, m_Camera->m_RenderView);
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }

    s32 picked = m_Scene->m_ElementManager->pickup(
        [this](const element::Element* e) { return m_MaskFlag == e->m_RenderCategory; }, 0);
    if (picked == 0) {
        return;
    }

    SetRendererView(*m_Manager->m_Renderer, m_CollectType, m_Camera->m_RenderView);
    {
        nn::gfx::GpuAddress camAddr;
        m_Camera->m_Uniform.getGpuAddress(&camAddr);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, camAddr, sizeof(Camera::Uniform));
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, camAddr, sizeof(Camera::Uniform));
    }
    buffer.current().SetBlendState(&m_Blend2);
    buffer.current().SetDepthStencilState(&m_MaskTest);
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);

    if (m_DrawsFill) {
        m_Manager->m_Renderer->m_SilhouetteDrawPass = 1;
        buffer.current().SetDepthStencilState(&m_StencilTest);
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
        m_Manager->m_Renderer->m_SilhouetteDrawPass = 0;
    }

    if (m_PreDraw) {
        m_PreDraw(buffer);
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);

    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(m_LinkedObj == nullptr || m_LinkedObj->isHidden(), 1, 0.655)) {
        {
            std::shared_ptr<FrameBuffer> shared = m_Manager->m_SharedFrameBuffer;
            std::shared_ptr<FrameBuffer> fb = m_Manager->m_FrameBuffer;
            shared->m_SharedDepth = fb->getDepthBuffer();
        }
        std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
        m_Manager->setScreenViewport(buffer);
        m_Shaders[!m_IsInBattle && !m_MaskIds.empty()]->m_Program->Load(&buffer.current());
        buffer.current().SetTextureAndSampler(
            0, nn::gfx::ShaderStage_Pixel,
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorTextureSlot(2), m_SamplerSlot);
        if (!m_IsInBattle && !m_MaskIds.empty()) {
            nn::gfx::GpuAddress matAddr;
            ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
            materials->m_Buffer.getGpuAddress(&matAddr);
            s32 current = buffer.m_Current;
            size_t size = materials->getSize();
            buffer.m_Buffers[current].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, matAddr, size);
        }
    } else {
        SilhouetteResolver* resolver = static_cast<SilhouetteResolver*>(m_LinkedObj);
        ClearTarget(resolver, buffer);
        resolver = static_cast<SilhouetteResolver*>(m_LinkedObj);
        const nn::gfx::ColorTargetView* target = resolver->m_Target->m_Targets.get();
        nn::gfx::DepthStencilView* depth =
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer()->m_Targets.get();
        buffer.current().SetRenderTargets(1, &target, depth);
        m_Manager->setScreenViewport(buffer);
        m_FillShader->m_Program->Load(&buffer.current());
    }

    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress constants = m_Uniform.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, constants, m_Uniform.m_Size);
    }
    if (m_LinkedObj == nullptr || m_LinkedObj->isHidden()) {
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
    } else {
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().SetBlendState(&m_FillBlend);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_SharedDepth = nullptr;

    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(!m_IsInBattle, 1, 0.6) && !m_MaskIds.empty() &&
        __builtin_expect_with_probability(m_StencilMask == 0, 1, 0.9)) {
        nn::gfx::BufferTextureCopyRegion region;
        region.SetDefault();
        region.SetBufferImageWidth(1);
        region.SetBufferImageHeight(1);
        region.EditTextureCopyRegion().SetWidth(1);
        region.EditTextureCopyRegion().SetHeight(1);
        s32 x = 0;
        s32 y = 0;
        if (m_GetScreenPos) {
            m_GetScreenPos(x, y);
        }
        region.EditTextureCopyRegion().SetOffsetU(x);
        region.EditTextureCopyRegion().SetOffsetV(y);
        buffer.current().CopyImageToBuffer(
            &m_FillUniform.m_Buffers[m_FillUniform.m_Current].m_Buffer,
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->m_Colors[2]->m_Texture.get(), region);
    }
}

namespace {

/** The arguments of a stencil-tested filter. */
ScreenSpaceObj::InitArg MakeStencilInitArg(s32 mode, bool test, u8 ref, u8 readMask, u8 writeMask, bool clears) {
    ScreenSpaceObj::InitArg arg = {};
    arg.m_BlendMode = mode;
    arg.m_Stencil.m_StencilTest = test;
    arg.m_Stencil.m_StencilRef = ref;
    arg.m_Stencil.m_StencilReadMask = readMask;
    arg.m_Stencil.m_StencilWriteMask = writeMask;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Equal;
    arg.m_Stencil.m_ClearsStencil = clears;
    return arg;
}

/** The constants calc writes: the colour in linear light and its opacity. */
struct Constants {
    f32 m_Color[3];
    f32 m_Alpha;
};

}  // namespace

Silhouette::Silhouette(Manager& manager, CollectType collectType, SpecialMaskFlag maskFlag,
                       SpecialMaskFlag hiddenMaskFlag, s32 stencilMask, bool drawsFill)
    : ScreenSpaceObj(manager, MakeStencilInitArg(util::BLEND_MODE_ALPHA, true, 0x03, 0x07, 0x07, true)),
      m_DrawsFill(drawsFill),
      m_Color(),
      m_Alpha(0.0f),
      m_FadeAlpha(1.0f),
      m_FadeTime(1.0f),
      m_FadeElapsed(1.0f),
      m_FadeRate(1.0f),
      m_FadeState(0),
      m_CollectType(collectType),
      m_MaskFlag(maskFlag),
      m_HiddenMaskFlag(hiddenMaskFlag),
      m_StencilMask(stencilMask),
      m_SamplerSlot(),
      m_FixMode(FIX_NONE),
      m_LinkedObj(nullptr),
      m_IsInBattle(false),
      m_SavedIsVisible(false),
      m_SavedFixMode(0),
      m_SavedThresholdBegin(0.0f),
      m_SavedThresholdEnd(0.01f) {
    m_Shaders[0] = std::make_shared<Shader>("filter", "silhouette");
    m_Shaders[0]->addOption("ignore_by_material_id", 0);
    m_Shaders[0]->selectProgram();
    m_Shaders[1] = std::make_shared<Shader>("filter", "silhouette");
    m_Shaders[1]->addOption("ignore_by_material_id", 1);
    m_Shaders[1]->selectProgram();
    m_FillShader = std::make_shared<Shader>("filter", "fill_color");
    m_FillShader->selectProgram();

    GpuMemory* bufferMemory = m_Manager->m_BufferMemory;
    m_Uniform.initialize(bufferMemory, 0x10);
    m_Uniform.clear<Constants>();
    m_Color[0] = 45;
    m_Color[1] = 30;
    m_Alpha = 0.75f;
    m_Color[2] = 20;
    m_ThresholdBegin = 0.0f;
    m_ThresholdEnd = 0.01f;
    m_FadeRate = 0.2f;

    util::InitializeBlendState(&m_Blend2, util::BLEND_MODE_OPAQUE, 1, 0xf, false);
    {
        // The fill: alpha blending into the red channel only.
        nn::gfx::BlendStateInfo info = {};
        info.SetDefault();
        nn::gfx::BlendTargetStateInfo target = {};
        target.SetDefault();
        target.SetBlendEnabled(true);
        target.SetChannelMask(nn::gfx::ChannelMask_Red);
        target.SetColorBlendFunction(nn::gfx::BlendFunction_Add);
        target.SetSourceColorBlendFactor(nn::gfx::BlendFactor_SourceAlpha);
        target.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_OneMinusSourceAlpha);
        info.SetBlendTargetStateInfoArray(&target, 1);
        nn::gfx::Device* device = &m_Manager->m_Device;
        void* memory = &m_FillBlendTargetMemory;
        size_t size = nn::gfx::BlendState::GetRequiredMemorySize(info);
        m_FillBlend.SetMemory(memory, size);
        m_FillBlend.Initialize(device, info);
    }
    // Marks the visible fragments with 1.
    util::InitializeDepthStencilState(&m_MaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(1);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(1);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(1);
    });
    // Marks with 3 the fragments that fail the depth test (the hidden parts).
    util::InitializeDepthStencilState(&m_MaskTest, [this](nn::gfx::DepthStencilStateInfo& info) {
        const SpecialMaskFlag& hiddenMaskFlag = m_HiddenMaskFlag;
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        u8 mask = hiddenMaskFlag == 0 ? 3 : 2;
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilReadMask(mask);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        front.SetStencilRef(3);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(3);
        info.SetStencilWriteMask(mask);
    });
    // The fragments behind a surface; with a stencil mask, only behind surfaces without its bits.
    util::InitializeDepthStencilState(&m_StencilTest, [stencilMask](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
        info.SetDepthTestEnabled(true);
        if (stencilMask != 0) {
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(stencilMask);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(0);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            back.SetStencilRef(0);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        }
    });

    m_FillUniform.initialize(bufferMemory, 4, nn::gfx::GpuAccess_Write);
    m_FillUniform.zero();
    {
        // The sampler's description: the default with point filtering.
        std::function<void(nn::gfx::SamplerInfo&)> samplerSetup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        };
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        if (samplerSetup) {
            samplerSetup(info);
        }
        m_Sampler.Initialize(&g_Manager->m_Device, info);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }
}

Silhouette::~Silhouette() {
    auto* dev0 = &g_Manager->m_Device;
    m_Sampler.Finalize(dev0);
    m_FillUniform.finalize();
    util::FinalizeBlendState(&m_Blend2);
    m_FillBlend.Finalize(&m_Manager->m_Device);
    m_MaskWrite.Finalize(&g_Manager->m_Device);
    m_MaskTest.Finalize(&g_Manager->m_Device);
    m_StencilTest.Finalize(&g_Manager->m_Device);
    m_Uniform.finalize();
}

/** Converts an 8-bit sRGB channel to linear. */
static f32 SrgbToLinear(s32 value) {
    f32 c = value / 255.0f;
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

/** Follows the screen size and runs the fade. */
void Silhouette::calc() {
    if (m_Manager->m_Renderer->m_DisablePlayerSil) {
        return;
    }
    ScreenSpaceObj::calc();
    m_Uniform.m_Current ^= 1;
    if (m_FixMode == FIX_RELEASED - 1 || m_FixMode == FIX_RELEASED) {
        m_FixMode = m_FixMode - 1;
    } else if (m_FixMode == FIX_NONE) {
        if (!m_DrawsFill) {
            m_FadeElapsed = 1.0f;
        } else {
            if (m_FadeState < 1) {
                m_FadeAlpha = m_Manager->m_Renderer->m_SilhouetteVisibility;
                // FAKE: the branch weight only decides the order of the code.
                if (m_ThresholdBegin < 0.01f && __builtin_expect_with_probability(!m_IsInBattle, 1, 0.6) && !m_MaskIds.empty() && m_StencilMask == 0) {
                    u8* data = m_FillUniform.map<u8>();
                    if (data != nullptr) {
                        for (s32 id : m_MaskIds) {
                            if (id == data[3]) {
                                m_FadeAlpha = 1.0f;
                                break;
                            }
                        }
                        m_FillUniform.m_Buffers[m_FillUniform.m_Current].m_Buffer.Unmap();
                    }
                }
            } else {
                m_FadeAlpha = 1.0f;
            }
            f32 t = (m_FadeAlpha - m_ThresholdBegin) / (m_ThresholdEnd - m_ThresholdBegin);
            t = std::min(std::max(t, 0.0f), 1.0f);
            f32 target = 1.0f - t;
            m_FadeTime = target;
            f32 current = m_FadeElapsed;
            f32 step = target - current;
            f32 keep = std::pow(0.98f, m_FadeRate * 30.0f);
            m_FadeElapsed = current + (1.0f - keep) * step;
        }
        if (m_FadeState > 0) {
            m_FadeState--;
        }
    }
    f32* color = static_cast<f32*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    if (color == nullptr) {
        return;
    }
    if (m_LinkedObj == nullptr || m_LinkedObj->isHidden()) {
        color[0] = SrgbToLinear(m_Color[0]);
        color[1] = SrgbToLinear(m_Color[1]);
        color[2] = SrgbToLinear(m_Color[2]);
        color[3] = m_Alpha * m_FadeElapsed;
    } else {
        color[0] = m_FadeElapsed;
        color[1] = m_FadeElapsed;
        color[2] = m_FadeElapsed;
        color[3] = m_FadeElapsed;
    }
    m_Uniform.unmap();
}

/** Adds a mask id to the ones draw lets through. */
void Silhouette::addMaskId(s32 id) {
    m_MaskIds.push_back(id);
}

/** EVENT_RESET_SCRIPT_SETTINGS releases the fix and resets the threshold. */
bool Silhouette::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        m_FixMode = FIX_NONE;
        setHiddenByScript(!m_IsVisible);
        setThreshold(0.0f);
    }
    return event == Renderer::EVENT_RESET_SCRIPT_SETTINGS;
}

}  // namespace filters

}  // namespace gfx
