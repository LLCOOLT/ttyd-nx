// gfx::PreHUD: the screen pass drawn before the HUD (its parameter set is "sharpen"). It corrects the frame
// ("filter"/"correct", by sharpen variation and gamma type) and, while a transition runs (EVENT_BLUR), blurs a
// copy of it ("pre_hud") step by step and draws it over the screen.

#include "gfx/pre_hud.h"

#include <algorithm>

#include "fake.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

/** Makes the shader `name` of `archive` in `shader`, with its program picked. */
void CreateShader(std::shared_ptr<Shader>* shader, const char* archive, const char* name) {
    *shader = std::make_shared<Shader>(archive, name);
    (*shader)->selectProgram();
}

/** True on a 3840x2160 screen. */
bool Is4K(const Manager* manager) {
    return manager->m_Width == 3840 && manager->m_Height == 2160;
}

}  // namespace

SharpenShaders::~SharpenShaders() = default;

PreHUD::PreHUD(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_SkipsHidden = false;
    m_PreHudBuffer = m_Manager->findColorBuffer("pre_hud");

    CreateShader(&m_SharpenShaders.copy(), "filter", "copy");
    for (s32 i = 0; i < 4; i++) {
        m_SharpenShaders.sharpen(i) = std::make_shared<Shader>("filter", "correct");
        m_SharpenShaders.sharpen(i)->addOption("sharpen", i)->selectProgram();
    }
    {
        ShaderVariations variations;
        variations.m_Options.reserve(16);
        variations.addOption("sharpen", 7, 4);
        variations.addOption("gamma_type", 10, 3);
        m_CorrectShaders = std::move(variations.build(m_Manager, "filter", 6, "correct"));
    }
    CreateShader(&m_Gauss9Shader, "filter", "fast_gauss9");
    CreateShader(&m_Gauss13Shader, "filter", "fast_gauss13");
    CreateShader(&m_FillShader, "filter", "fill_color");

    for (util::TextureSet& texture : m_BlurTextures) {
        texture.initialize(1920, 1080, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, nullptr, {});
    }

    GpuMemory* bufferMemory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(bufferMemory, sizeof(Params));
    m_ParamBuffer.clear<Params>();
    m_HorizontalBuffer.initialize(bufferMemory, sizeof(BlurStep));
    m_HorizontalBuffer.clear<BlurStep>();
    m_VerticalBuffer.initialize(bufferMemory, sizeof(BlurStep));
    m_VerticalBuffer.clear<BlurStep>();
    m_FillBuffer.initialize(bufferMemory, sizeof(nn::util::Float4));
    m_FillBuffer.clear<nn::util::Float4>();

    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    util::InitializeBlendState(&m_FillBlend, util::BLEND_MODE_ALPHA, 1, 0xf, false);
    m_UsesSharpFilterExMode = false;
    m_ClearsBlur = true;
}

PreHUD::~PreHUD() {
    m_BlurTextures[0].finalize();
    m_BlurTextures[1].finalize();
    m_Sampler.finalize();
    m_ParamBuffer.finalize();
    m_HorizontalBuffer.finalize();
    m_VerticalBuffer.finalize();
    m_FillBuffer.finalize();
    util::FinalizeBlendState(&m_FillBlend);
}

/** Writes the constants and advances the transition. */
void PreHUD::calc() {
    ScreenSpaceObj::calc();
    m_Manager->m_HasScreenCapture = true;
    m_HasBrightness = false;
    m_ParamBuffer.m_Current ^= 1;
    m_HorizontalBuffer.m_Current ^= 1;
    m_VerticalBuffer.m_Current ^= 1;
    m_FillBuffer.m_Current ^= 1;

    {
        Params* params = static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
        params->m_Brightness = m_Brightness;
        params->m_RoundColorLimit = m_RoundColorLimit;
        params->m_Contrast = m_Contrast;
        f32 curve;
        if (m_Brightness >= 1.0f) {
            f32 t = std::max(m_Brightness - 1.0f, 0.0f);
            curve = t + (t * (2.0f - t) - t) * 0.7f;
        } else {
            f32 t = std::max(1.0f - m_Brightness, 0.0f);
            f32 square = t * t;
            curve = (3.0 - 2.0 * t) * square;
            curve = curve + curve;
        }
        params->m_Curve = curve;
        params->m_InvWidth = 1.0f / m_Manager->m_Width;
        params->m_InvHeight = 1.0f / m_Manager->m_Height;
        params->m_Sharpen = m_SharpenStrength;
        params->m_SharpenQuarter = (m_SharpenStrength - 1.0f) * 0.25f;
        m_ParamBuffer.unmap();
    }
    {
        BlurStep* step = static_cast<BlurStep*>(m_HorizontalBuffer.m_Buffers[m_HorizontalBuffer.m_Current].m_Buffer.Map());
        s32 width = m_Manager->m_Width;
        s32 height = m_Manager->m_Height;
        bool docked = m_Manager->m_IsDocked;
        step->m_Y = 0.0f;
        f32 texel = docked ? 1.0f / 1920.0f : 1.0f / 1280.0f;
        if (width == 3840 && height == 2160) {
            texel = 1.0f / 3840.0f;
        }
        step->m_X = texel;
        if (Is4K(m_Manager)) {
            step->m_X = texel + texel;
        }
        m_HorizontalBuffer.unmap();
    }
    {
        BlurStep* step = static_cast<BlurStep*>(m_VerticalBuffer.m_Buffers[m_VerticalBuffer.m_Current].m_Buffer.Map());
        step->m_X = 0.0f;
        s32 width = m_Manager->m_Width;
        s32 height = m_Manager->m_Height;
        bool docked = m_Manager->m_IsDocked;
        f32 texel = docked ? 1.0f / 1080.0f : 1.0f / 720.0f;
        if (width == 3840 && height == 2160) {
            texel = 1.0f / 2160.0f;
        }
        step->m_Y = texel;
        if (Is4K(m_Manager)) {
            step->m_Y = texel + texel;
        }
        m_VerticalBuffer.unmap();
    }
    {
        float32x4_t* color = static_cast<float32x4_t*>(m_FillBuffer.m_Buffers[m_FillBuffer.m_Current].m_Buffer.Map());
        f32 alpha = m_Step < m_StepCount ? m_Step / m_StepCount * m_FillAlpha : m_FillAlpha;
        *color = float32x4_t{0.0f, 0.0f, 0.0f, alpha};
        m_FillBuffer.unmap();
    }

    if (!m_IsTransitioning) {
        return;
    }
    f32 step;
    f32 add;
    if (m_TransitionState == TRANSITION_START) {
        m_TransitionState = TRANSITION_COPY_FRAME;
        return;
    } else if (m_TransitionState == TRANSITION_COPY_FRAME) {
        m_Manager->m_DrawMask &= ~Manager::DRAW_MASK_SCENES;
        step = m_StepRate;
        add = m_Step;
        m_TransitionState++;
    } else {
        step = m_Step;
        m_PrevStep = step;
        if (static_cast<s32>(step) >= m_StepCount) {
            return;
        }
        add = m_StepRate;
    }
    m_Step = step + add;
}

/** Draws the pass, and every step of a transition at once when m_DrawsAllSteps. */
void PreHUD::draw(CommandBuffer& buffer) {
    drawFilter(buffer);
    if (m_DrawsAllSteps) {
        while (static_cast<s32>(m_Step) < m_StepCount) {
            calc();
            drawFilter(buffer);
        }
        calc();
        drawFilter(buffer);
        m_DrawsAllSteps = false;
    }
}

/** Draws the corrected frame or, during a transition, the blurred one. */
void PreHUD::drawFilter(CommandBuffer& buffer) {
    if (m_ClearsBlur) {
        s32 current = buffer.m_Current;
        ColorBuffer* target = m_BlurTextures[0].m_Texture.get();
        buffer.m_Buffers[current].ClearColor(target->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        current = buffer.m_Current;
        target = m_BlurTextures[1].m_Texture.get();
        buffer.m_Buffers[current].ClearColor(target->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        m_ClearsBlur = false;
    }
    const int barrier = NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;
    // Kept (possibly original): the branch weights on the transition's state and on m_HasBrightness.
    if (!m_IsTransitioning || __builtin_expect(m_TransitionState < TRANSITION_BLUR, 1)) {
        // The correction of the frame.
        nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
        std::shared_ptr<FrameBuffer>(m_Manager->m_SceneFrameBuffer)->setRenderTargets(buffer);
        m_Manager->setSceneViewport(buffer);
        s32 variation;
        bool isW4k = m_Manager->m_Width == 3840;
        bool isH4k = m_Manager->m_Height == 2160;
        if (isW4k & isH4k) {
            variation = 0;
        } else if (!m_UsesSharpFilterExMode) {
            variation = m_RoundColorLimit < 1.0f ? 3 : 1;
        } else {
            variation = 2;
        }
        // The gamma type: 0 off, 1 brighter, 2 darker.
        s32 gamma = 0;
        if (m_UsesGamma) {
            if (m_Brightness >= 1.0f) {
                gamma = 1;
            } else {
                gamma = 2;
            }
        }
        m_CorrectShaders[gamma * 4 + variation]->m_Program->Load(&buffer.current());
        {
            s32 current = buffer.m_Current;
            const nn::gfx::GpuAddress& address = m_ParamBuffer.gpuAddress();
            buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
        }
        nn::gfx::DescriptorSlot frame =
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, frame, m_Sampler.m_Slot);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
    // The frame is copied into "pre_hud" when only the brightness is set, and by the first frame of a
    // transition.
    s32 state = TRANSITION_COPY_FRAME;
    if (m_IsTransitioning) {
        // FAKE: FAKE_CLOBBER has no effect; the state is read again after it.
        FAKE_CLOBBER();
        state = m_TransitionState;
    } else if (__builtin_expect(!m_HasBrightness, 0)) {
        return;
    }
    if (__builtin_expect_with_probability(state == TRANSITION_COPY_FRAME, 1, 0.7)) {
        nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
        const nn::gfx::ColorTargetView* target = m_PreHudBuffer->m_Targets.get();
        buffer.current().SetRenderTargets(1, &target, nullptr);
        m_Manager->setSceneViewport(buffer);
        m_SharpenShaders.copy()->m_Program->Load(&buffer.current());
        nn::gfx::DescriptorSlot copy =
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, copy, m_Sampler.m_Slot);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        if (!m_IsTransitioning) {
            return;
        }
        state = m_TransitionState;
    }
    // FAKE: the branch weight only decides the order of the code.
    if (__builtin_expect_with_probability(state < TRANSITION_BLUR, 0, 0.75)) {
        return;
    }

    // The blur: one horizontal and one vertical pass per step since the last frame.
    if (static_cast<s32>(m_Step) <= m_StepCount) {
        f32 prevStep = m_PrevStep;
        f32 rate = m_StepRate;
        m_Manager->setSceneViewport(buffer);
        m_Gauss13Shader->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        for (s32 i = 0, n = static_cast<s32>(m_Step) - static_cast<s32>(m_PrevStep); i < n; i++) {
            nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
            {
                const nn::gfx::ColorTargetView* target = m_BlurTextures[1].m_Texture->m_Targets.get();
                buffer.current().SetRenderTargets(1, &target, nullptr);
            }
            {
                nn::gfx::GpuAddress horizontal;
                m_HorizontalBuffer.getGpuAddress(&horizontal);
                buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, horizontal, sizeof(BlurStep));
            }
            // The first frame of the blur reads the copied frame, the later ones the last result.
            nn::gfx::DescriptorSlot source =
                prevStep < rate ? m_PreHudBuffer->getSlot() : m_BlurTextures[0].m_TextureSlot;
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_Sampler.m_Slot);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

            nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
            {
                const nn::gfx::ColorTargetView* target = m_BlurTextures[0].m_Texture->m_Targets.get();
                buffer.current().SetRenderTargets(1, &target, nullptr);
            }
            {
                nn::gfx::GpuAddress vertical;
                m_VerticalBuffer.getGpuAddress(&vertical);
                buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, vertical, sizeof(BlurStep));
            }
            source = m_BlurTextures[1].m_TextureSlot;
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, source, m_Sampler.m_Slot);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
    }

    // The blurred frame over the screen, then the fill.
    nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SceneFrameBuffer)->setRenderTargets(buffer);
    m_Manager->setSceneViewport(buffer);
    m_SharpenShaders.sharpen(0)->m_Program->Load(&buffer.current());
    nn::gfx::DescriptorSlot blur0 = m_BlurTextures[0].m_TextureSlot;
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, blur0, m_Sampler.m_Slot);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_ParamBuffer.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    if (m_Fills) {
        m_FillShader->m_Program->Load(&buffer.current());
        nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
        nn::gfx::GpuAddress fill;
        m_FillBuffer.getGpuAddress(&fill);
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, fill, sizeof(nn::util::Float4));
        buffer.current().SetBlendState(&m_FillBlend);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

/** Clears the scene's colours while hidden. */
void PreHUD::drawHidden(CommandBuffer& buffer) {
    std::shared_ptr<FrameBuffer>(m_Manager->m_SceneFrameBuffer)->clearColors(buffer);
}

/**
 * EVENT_RESIZE resizes the blur textures, EVENT_RESET_SCRIPT_SETTINGS clears the SetSharpFilterExMode switch,
 * EVENT_LDR_CORRECTION sets the brightness, and EVENT_BLUR starts or ends a transition.
 */
bool PreHUD::onEvent(s32 event, const void* arg) {
    const f32* args = static_cast<const f32*>(arg);
    switch (event) {
    case Renderer::EVENT_RESIZE: {
        bool isDocked = m_Manager->m_IsDocked;
        bool isW4k = (m_Manager->m_Width == 3840);
        bool isH4k = (m_Manager->m_Height == 2160);
        bool is4k = isW4k & isH4k;
        s32 w = isDocked ? 1920 : 1280;
        s32 h = isDocked ? 1080 : 720;
        s32 width = is4k ? 3840 : w;
        s32 height = is4k ? 2160 : h;
        for (s32 i = 0; i < 2; i++) {
            util::TextureSet& texture = m_BlurTextures[i];
            texture.m_Texture->resize(width, height);
            texture.m_TextureSlot = texture.m_Texture->getSlot();
            texture.m_Width = width;
            texture.m_Height = height;
        }
        m_ClearsBlur = true;
        if (m_IsTransitioning) {
            m_DrawsAllSteps = true;
            m_Manager->m_DrawMask |= Manager::DRAW_MASK_SCENES;
            m_TransitionState = TRANSITION_START;
            m_PrevStep = 0.0f;
            m_Step = 0.0f;
        }
        return true;
    }
    case Renderer::EVENT_RESET_SCRIPT_SETTINGS:
        m_UsesSharpFilterExMode = false;
        return true;
    case Renderer::EVENT_LDR_CORRECTION:
        m_HasBrightness = static_cast<s32>(args[0]) != 0;
        m_Brightness = args[1];
        return true;
    case Renderer::EVENT_BLUR:
        m_IsTransitioning = static_cast<s32>(args[0]) == 1;
        m_TransitionState = TRANSITION_START;
        m_Fills = static_cast<s32>(args[3]) == 1;
        m_Manager->m_DrawMask |= Manager::DRAW_MASK_SCENES;
        if (m_IsTransitioning) {
            m_PrevStep = 0.0f;
            m_Step = 0.0f;
            m_StepRate = args[1] / args[2];
            m_StepCount = static_cast<s32>(args[1]);
        }
        if (m_Fills) {
            m_FillAlpha = args[4];
        }
        m_DrawsAllSteps = static_cast<s32>(args[5]) == 1;
        return true;
    }
    return false;
}

/** Exchanges the "sharpen" parameters with `archive`; the limit is only written when it is not 1. */
void PreHUD::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_SharpenStrength = 3.0f;
        m_RoundColorLimit = 1.0f;
    }
    archive.pushPrefix("sharpen");
    if (archive.m_IsReading || m_RoundColorLimit != 1.0f) {
        archive.exchange("round_color_limit", &m_RoundColorLimit, m_RoundColorLimit);
    }
    archive.popPrefix();
}

}  // namespace gfx
