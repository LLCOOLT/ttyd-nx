// gfx::post::Bloom.
//
// Lambda numbers: main numbers the element filter of _writeBloomMask $_0, then one lambda that
// left no code ($_1, taken here by the parameter buffer's fill), and the constructor's state
// lambdas $_2-$_7, so the
// constructor comes after _writeBloomMask here.

#include "gfx/post/bloom.h"

#include <cmath>

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {
namespace post {

static_assert(offsetof(Bloom, m_BlurBuffers) == 0x790, "");
static_assert(offsetof(Bloom, m_BlurTargets) == 0xd18, "");
static_assert(offsetof(Bloom, m_CopyBlend) == 0x11e0, "");
static_assert(offsetof(Bloom, m_PointSampler) == 0x1270, "");
static_assert(offsetof(Bloom, m_DepthTest) == 0x130c, "");

namespace {

// Writes the buffer to fill next with the 9-tap Gaussian of blur size `level` (the deviation
// doubles with each size) and the tap step, and moves to the other buffer.
void WriteBlurParams(UniformBuffer& buffer, s32 level, bool horizontal, f32 stepX, f32 stepY) {
    Bloom::BlurParams* params = static_cast<Bloom::BlurParams*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
    if (horizontal) {
        params->m_TexelStep[0] = stepX;
        params->m_TexelStep[1] = 0.0f;
    } else {
        params->m_TexelStep[0] = 0.0f;
        params->m_TexelStep[1] = stepY;
    }
    f32 scale = std::ldexp(1.0, level);
    f32 sigma = std::ldexp(1.0, level) * 0.25;
    f32 weights[5];
    f32 sum = 0.0f;
    for (s32 tap = 0; tap < 5; tap++) {
        weights[tap] = std::exp((sigma * tap) * -(sigma * tap)) * scale;
        sum += tap == 0 ? weights[tap] : weights[tap] * 2.0f;
    }
    f32 norm = 1.0f / sum;
    for (s32 tap = 0; tap < 5; tap++) {
        weights[tap] *= norm;
    }
    params->m_Weights[0] = weights[4];
    params->m_Weights[1] = weights[3];
    params->m_Weights[2] = weights[2];
    params->m_Weights[3] = weights[1];
    params->m_Weights[4] = weights[0];
    params->m_Weights[5] = weights[0];
    buffer.unmap();
    buffer.m_Current ^= 1;
}

}  // namespace

bool Bloom::_writeBloomMask(CommandBuffer& buffer) {
    m_DrawsMeshBloomMask = m_UsesMeshBloomMask;
    if (!m_UsesMeshBloomMask) {
        return false;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return (e->m_Flags & element::Element::FLAG_BLOOM_MASK) != 0; }, 0);
    if (count >= 1) {
        {
            s32 current = buffer.m_Current;
            nn::gfx::ColorTargetView* clearTarget = m_LdrBuffer->m_Targets.get();
            buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);

        }
        s32 current = buffer.m_Current;
        const nn::gfx::ColorTargetView* target = m_LdrBuffer->m_Targets.get();
        {
            std::shared_ptr<FrameBuffer> frame(m_Manager->m_FrameBuffer);
            nn::gfx::DepthStencilView* depth = frame->getDepthBuffer()->m_Targets.get();
            buffer.m_Buffers[current].SetRenderTargets(1, &target, depth);
        }

        m_Manager->setViewport(buffer, m_LdrBuffer->m_Info->GetWidth(), m_LdrBuffer->m_Info->GetHeight());
        {
            nn::gfx::GpuAddress address;
            m_Camera->m_Uniform.getGpuAddress(&address);
            nn::gfx::CommandBuffer& cmd = buffer.current();
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
            cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);

        }
        buffer.current().SetBlendState(&m_MaskBlend);
        buffer.current().SetDepthStencilState(&m_DepthTest);
        {
            Manager* manager = m_Manager;
            manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
        }
        Renderer* renderer = m_Manager->m_Renderer;
        renderer->m_DrawCaches[renderer->m_Manager->getDrawThreadIndex()] = {};

        m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);

        return true;
    }
    return false;
}

void Bloom::draw(CommandBuffer& buffer) {
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* clearTarget = m_HdrBuffer->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    for (s32 i = 0; i < 4; i++) {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* clearTarget = m_BlurTargets[i].m_Texture->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    for (s32 i = 0; i < 4; i++) {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* clearTarget = m_BlurWorkTargets[i].m_Texture->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(clearTarget, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);

    bool hasMask = _writeBloomMask(buffer);
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    }
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    ColorBuffer* brightTarget = m_HdrBuffer;
    // Main copies the frame buffer (and reads m_HdrBuffer before it) whether or not the mask is used.
    DepthBuffer* depthBuffer = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthBuffer();
    if (m_Settings.m_EnablesFastMode) {
        brightTarget = m_BlurTargets[m_Quality].m_Texture.get();
    }
    {
        const nn::gfx::ColorTargetView* target = brightTarget->m_Targets.get();
        s32 current = buffer.m_Current;
        nn::gfx::DepthStencilView* depth = m_UsesMeshBloomMask ? depthBuffer->m_Targets.get() : nullptr;
        buffer.m_Buffers[current].SetRenderTargets(1, &target, depth);
        m_Manager->setViewport(buffer, brightTarget->m_Info->GetWidth(), brightTarget->m_Info->GetHeight());
        nn::gfx::DescriptorSlot sceneSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorTextureSlot(0);
        nn::gfx::DescriptorSlot secondColorSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorTextureSlot(1);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, sceneSlot, m_LinearSampler.m_Slot);
        current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& pointSlot = m_PointSampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, secondColorSlot, pointSlot);

        if (hasMask) {
            nn::gfx::DescriptorSlot maskSlot = m_LdrBuffer->getSlot();
            buffer.current().SetDepthStencilState(&m_DepthStencil);
            buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, maskSlot, m_PointSampler.m_Slot);
            m_BloomShaders[2]->m_Program->Load(&buffer.current());
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        } else {
            if (m_Settings.m_EnablesBloom) {
                if (m_UsesMeshBloomMask) {
                    buffer.current().SetDepthStencilState(&m_StencilNotEqual);
                }
                const std::shared_ptr<Shader>& shader =
                    !m_Settings.m_IsMaskBinarization ? m_BloomShaders[0] : m_MaskShader;
                shader->m_Program->Load(&buffer.current());
                nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
            }
            if (m_UsesMeshBloomMask) {
                buffer.current().SetDepthStencilState(&m_StencilEqual);
                m_BloomShaders[1]->m_Program->Load(&buffer.current());
                nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
            }
        }
    }

    buffer.current().SetDepthStencilState(&m_DepthStencil);
    s32 first = m_Quality + (m_Settings.m_EnablesFastMode ? 1 : 0);
    m_BloomShaders[m_Settings.m_EnablesSmoothFilter ? 7 : 6]->m_Program->Load(&buffer.current());
    // Downsample the bright pass through the blur sizes. Main peels the first size (its `level ==
    // first` source) and counts the rest from first - 3 up to 0.
    for (s32 level = first; level <= 3; level++) {
        nvnCommandBufferBarrier(buffer.currentNvn(),
                                NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        nn::gfx::ColorTargetView* target = m_BlurTargets[level].m_Texture->m_Targets.get();
        const nn::gfx::ColorTargetView* ctarget = target;
        buffer.current().ClearColor(target, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        buffer.current().SetRenderTargets(1, &ctarget, nullptr);
        f32 width = m_BlurTargets[level].m_Width;
        f32 height = m_BlurTargets[level].m_Height;
        m_Manager->setViewport(buffer, width, height);
        if (level == first) {
            s32 current = buffer.m_Current;
            nn::gfx::DescriptorSlot srcSlot = brightTarget->getSlot();
            buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, srcSlot,
                                                           m_LinearSampler.m_Slot);
        } else {
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_BlurTargets[level - 1].m_TextureSlot,
                                                  m_BlurTargets[level - 1].m_SamplerSlot);
        }
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    // Blur each size (horizontal into the work target, vertical back), then add it into the next
    // larger size. The blur's render-target pointers live across the constant-buffer addresses
    // (they take a stack slot of their own in main); the block ends before the break.
    for (s32 level = 3; level >= m_Quality; level--) {
        {
            m_Manager->setViewport(buffer, m_BlurTargets[level].m_Width, m_BlurTargets[level].m_Height);
            Shader* hShader = level > 1 ? m_BloomShaders[5].get() : m_BloomShaders[4].get();
            hShader->m_Program->Load(&buffer.current());
            buffer.current().SetBlendState(&m_Blend);
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            const nn::gfx::ColorTargetView* workTarget = m_BlurWorkTargets[level].m_Texture->m_Targets.get();
            buffer.current().SetRenderTargets(1, &workTarget, nullptr);
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_BlurTargets[level].m_TextureSlot,
                                                  m_BlurTargets[level].m_SamplerSlot);
            {
                s32 current = buffer.m_Current;
                nn::gfx::GpuAddress address;
                m_BlurBuffers[level][0].getGpuAddress(&address);
                buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address,
                                                            sizeof(BlurParams));
                buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address,
                                                            sizeof(BlurParams));
            }
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        {
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            const nn::gfx::ColorTargetView* blurTarget = m_BlurTargets[level].m_Texture->m_Targets.get();
            buffer.current().SetRenderTargets(1, &blurTarget, nullptr);
            s32 current = buffer.m_Current;
            const nn::gfx::DescriptorSlot& textureSlot = m_BlurWorkTargets[level].m_TextureSlot;
            const nn::gfx::DescriptorSlot& samplerSlot = m_BlurWorkTargets[level].m_SamplerSlot;
            buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, textureSlot, samplerSlot);
            {
                current = buffer.m_Current;
                nn::gfx::GpuAddress address;
                m_BlurBuffers[level][1].getGpuAddress(&address);
                buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address,
                                                            sizeof(BlurParams));
                buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address,
                                                            sizeof(BlurParams));
            }
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        if (level == m_Quality) {
            break;
        }
        {
            nvnCommandBufferBarrier(buffer.currentNvn(),
                                    NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
            m_Manager->setViewport(buffer, m_BlurTargets[level - 1].m_Width, m_BlurTargets[level - 1].m_Height);
            m_BloomShaders[8]->m_Program->Load(&buffer.current());
            {
                const nn::gfx::ColorTargetView* upTarget = m_BlurTargets[level - 1].m_Texture->m_Targets.get();
                buffer.current().SetRenderTargets(1, &upTarget, nullptr);
            }
            buffer.current().SetBlendState(&m_CopyBlend);
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_BlurTargets[level].m_TextureSlot,
                                                  m_BlurTargets[level].m_SamplerSlot);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
    }

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetBlendState(&m_BloomBlend);
    m_Manager->setFrameBufferView(buffer);
    m_BloomShaders[9]->m_Program->Load(&buffer.current());
    {
        util::TextureSet& result = m_BlurTargets[m_Quality];
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, result.m_TextureSlot, result.m_SamplerSlot);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& textureSlot = m_BlurTargets[m_Quality].m_TextureSlot;
        const nn::gfx::DescriptorSlot& samplerSlot = m_BlurTargets[m_Quality].m_SamplerSlot;
        buffer.m_Buffers[current].SetTextureAndSampler(0x1a, nn::gfx::ShaderStage_Pixel, textureSlot, samplerSlot);
    }
}

bool Bloom::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        const nn::util::Float2* size = static_cast<const nn::util::Float2*>(arg);
        s32 screenWidth = size->x;
        s32 screenHeight = size->y;
        for (s32 i = 0; i < 4; i++) {
            s32 width = screenWidth / (2 << i) / 2 * 2;
            s32 height = screenHeight / (2 << i) / 2 * 2;
            m_BlurTargets[i].resize(width, height);
            m_BlurWorkTargets[i].resize(width, height);
        }
    }
    return event == 0;
}

void Bloom::calc() {
    ScreenSpaceObj::calc();
    m_ParamBuffer.m_Current ^= 1;
    for (auto& sizes : m_BlurBuffers) {
        for (UniformBuffer& buffer : sizes) {
            buffer.m_Current ^= 1;
        }
    }
    Params* params = static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
    params->m_Threshold.x = m_Settings.m_Threshold;
    params->m_Threshold.z = m_Settings.m_CustomThreshold;
    params->m_Threshold.y = m_Settings.m_Power;
    params->m_Threshold.w = m_Settings.m_CustomPower;
    params->m_Blend = {m_Settings.m_BlendFactor, m_Settings.m_EnablesBloom ? 1.0f : 0.0f, 0.0f, 0.0f};
    params->m_Unused = {0.0f, 0.0f, 0.0f, 0.0f};
    m_ParamBuffer.unmap();
    for (s32 level = 0; level < 4; level++) {
        s32 width = m_Manager->m_Width / (2 << level) / 2 * 2;
        s32 height = m_Manager->m_Height / (2 << level) / 2 * 2;
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            BlurParams* blur = static_cast<BlurParams*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
            if (dir == 0) {
                blur->m_TexelStep[0] = 1.0f / width;
                blur->m_TexelStep[1] = 0.0f;
            } else {
                blur->m_TexelStep[0] = 0.0f;
                blur->m_TexelStep[1] = 1.0f / height;
            }
            buffer.unmap();
        }
    }
}

// 0x710090e618
Bloom::Bloom(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    for (s32 i = 0; i < 10; i++) {
        m_BloomShaders[i] = std::make_shared<Shader>("posteft", "bloom");
        m_BloomShaders[i]->addOption("shader_pass", i);
        m_BloomShaders[i]->addOption("is_mask_binarization", 0);
        m_BloomShaders[i]->selectProgram();
    }
    m_MaskShader = std::make_shared<Shader>("posteft", "bloom");
    m_MaskShader->addOption("shader_pass", 0);
    m_MaskShader->addOption("is_mask_binarization", 1);
    m_MaskShader->selectProgram();
    m_CopyDepthShader = std::make_shared<Shader>("filter", "copy_depth2");
    m_CopyDepthShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, sizeof(Params));
    // The lambda leaves no code but takes main's $_1 (header comment).
    auto setup = [](void* params) { new (params) Params; };
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
        m_ParamBuffer.unmap();
        m_ParamBuffer.m_Current ^= 1;
    }
    for (size_t level = 0; level < 4; level++) {
        s32 shift = static_cast<s32>(level) + 1;
        s32 width = (1600 >> shift) & ~1;
        s32 height = (900 >> shift) & ~1;
        f32 stepY = 1.0f / height;
        f32 stepX = 1.0f / width;
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            buffer.initialize(memory, sizeof(BlurParams));
            // One write per buffer: main picks the step after the first Map, not before a loop.
            WriteBlurParams(buffer, level, dir == 0, stepX, stepY);
            WriteBlurParams(buffer, level, dir == 0, stepX, stepY);
        }
    }

    m_HdrBuffer = m_Manager->findColorBuffer("full_r11g11b10");
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    for (s32 i = 0; i < 4; i++) {
        s32 width = (800u >> i) & ~1u;
        s32 height = (450u >> i) & ~1u;
        // FAKE: byte addresses keep main's per-call add (no CSE with the array constructor's begin).
        util::TextureSet* blur = reinterpret_cast<util::TextureSet*>(
            reinterpret_cast<uintptr_t>(this) + offsetof(Bloom, m_BlurTargets) + i * sizeof(util::TextureSet));
        blur->initialize(width, height, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr, {});
        util::TextureSet* work = reinterpret_cast<util::TextureSet*>(
            reinterpret_cast<uintptr_t>(this) + offsetof(Bloom, m_BlurWorkTargets) + i * sizeof(util::TextureSet));
        work->initialize(width, height, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr, {});
    }
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");

    util::InitializeDepthStencilState(
        &m_StencilWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
            back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilNotEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_CopyBlend, 0xb, 1, 0xf, false);
    util::InitializeBlendState(&m_BloomBlend, 2, 1, 0xf, false);
    util::InitializeBlendState(&m_MaskBlend, 5, 1, 0xf, false);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); });
    m_Quality = QUALITY_CHEAP;
}

// 0x710090f854
Bloom::~Bloom() {
    m_PointSampler.finalize();
    util::FinalizeBlendState(&m_CopyBlend);
    util::FinalizeBlendState(&m_BloomBlend);
    util::FinalizeBlendState(&m_MaskBlend);
    for (s32 i = 0; i < 4; i++) {
        m_BlurTargets[i].finalize();
        m_BlurWorkTargets[i].finalize();
    }
    m_LinearSampler.finalize();
    m_ParamBuffer.finalize();
    for (auto& sizes : m_BlurBuffers) {
        for (UniformBuffer& buffer : sizes) {
            buffer.finalize();
        }
    }
    m_Finalizer.finalize();
}

void Bloom::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Settings.m_Threshold = 1.0f;
        m_Settings.m_Power = 1.0f;
        m_Settings.m_CustomThreshold = 1.0f;
        m_Settings.m_CustomPower = 1.0f;
        m_Settings.m_BlendFactor = 1.0f;
        m_Settings.m_IsMaskBinarization = false;
        m_Settings.m_EnablesFastMode = false;
        m_Settings.m_EnablesBloom = true;
        m_Settings.m_EnablesSmoothFilter = false;
        m_UsesMeshBloomMask = false;
    }
    archive.pushPrefix("bloom");
    bool visible = exchangeVisible(archive);
    bool expensive = !archive.m_IsReading && m_Quality != QUALITY_CHEAP;
    if (visible) {
        archive.exchange("isMaskBinarization", &m_Settings.m_IsMaskBinarization, m_Settings.m_IsMaskBinarization);
        archive.exchange("threshold", &m_Settings.m_Threshold, m_Settings.m_Threshold);
        archive.exchange("power", &m_Settings.m_Power, m_Settings.m_Power);
        archive.exchange("custom_threshold", &m_Settings.m_CustomThreshold, m_Settings.m_CustomThreshold);
        archive.exchange("custom_power", &m_Settings.m_CustomPower, m_Settings.m_CustomPower);
        archive.exchange("blendfactor", &m_Settings.m_BlendFactor, m_Settings.m_BlendFactor);
        archive.exchange("expensiveOption", &expensive, expensive);
        archive.exchange("meshBloomMask", &m_UsesMeshBloomMask, m_UsesMeshBloomMask);
        archive.exchange("enableFastMode", &m_Settings.m_EnablesFastMode, m_Settings.m_EnablesFastMode);
        archive.exchange("enableSmoothFilter", &m_Settings.m_EnablesSmoothFilter, m_Settings.m_EnablesSmoothFilter);
        archive.exchange("enableBloom", &m_Settings.m_EnablesBloom, m_Settings.m_EnablesBloom);
    }
    if (archive.m_IsReading) {
        m_Quality = expensive ? QUALITY_EXPENSIVE : QUALITY_CHEAP;
    }
    archive.popPrefix();
}

}  // namespace post
}  // namespace gfx
