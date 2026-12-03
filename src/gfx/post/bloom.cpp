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

// Lets `setup` write both buffers of `buffer`, flushing each.
template <class T>
void FillFlushed(UniformBuffer& buffer, const std::function<void(T*)>& setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(static_cast<T*>(buffer.m_Buffers[buffer.m_Current].Map()));
        buffer.m_Buffers[buffer.m_Current].FlushMappedRange(0, buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

// Fills both buffers of `buffer` with the 9-tap Gaussian of blur size `level` (the deviation
// doubles with each size) and the tap step.
void FillBlurParams(UniformBuffer& buffer, s32 level, f32 stepX, f32 stepY) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        Bloom::BlurParams* params = static_cast<Bloom::BlurParams*>(buffer.m_Buffers[buffer.m_Current].Map());
        params->m_TexelStep[0] = stepX;
        params->m_TexelStep[1] = stepY;
        f32 scale = std::ldexp(1.0, level);
        f32 sigma = std::ldexp(1.0, level) * 0.25;
        f32 weights[5];
        for (s32 tap = 0; tap < 5; tap++) {
            f32 x = sigma * tap;
            weights[tap] = std::exp(x * -x) * scale;
        }
        f32 sum = 0.0f + weights[0];
        for (s32 tap = 1; tap < 5; tap++) {
            sum = sum + weights[tap] + weights[tap];
        }
        f32 norm = 1.0f / sum;
        params->m_Weights[0] = weights[4] * norm;
        params->m_Weights[1] = weights[3] * norm;
        params->m_Weights[2] = weights[2] * norm;
        params->m_Weights[3] = weights[1] * norm;
        params->m_Weights[4] = weights[0] * norm;
        params->m_Weights[5] = weights[0] * norm;
        buffer.m_Buffers[buffer.m_Current].FlushMappedRange(0, buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

}  // namespace

// Incomplete: only the pickup and the draw of the picked elements are written; the states set
// around them are not decompiled yet (the function is inlined into draw, which stays U).
void Bloom::_writeBloomMask(CommandBuffer& buffer) {
    m_DrawsMeshBloomMask = m_UsesMeshBloomMask;
    if (!m_UsesMeshBloomMask) {
        return;
    }
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return (e->m_Flags & element::Element::FLAG_BLOOM_MASK) != 0; }, 0);
    if (count >= 1) {
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 1);
    }
}

// 0x71009101e4
// Draft of the structure: the mask pass is written, the blur and bloom passes only in outline.
void Bloom::draw(CommandBuffer& buffer) {
    // Clears every blur target.
    for (s32 i = 0; i < 4; i++) {
        buffer.current().ClearColor(m_BlurTargets[i].m_Texture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        buffer.current().ClearColor(m_BlurWorkTargets[i].m_Texture->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f,
                                    nullptr);
    }
    // TODO: main clears a ninth target here (the LDR buffer's view).
    buffer.current().SetBlendState(&m_BloomBlend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);

    // The elements that mask the bloom write the stencil, drawn with the camera's constants.
    // TODO: main binds the LDR buffer's target with the frame buffer's depth, the viewport of
    // the target's size and the camera's constant buffer (slot 2, 0x1f0 bytes) around it, with
    // m_MaskBlend and m_StencilWrite.
    _writeBloomMask(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
        buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    }

    // The bright pass into the first blur target of the quality (one smaller in the fast mode),
    // from the HDR buffer: pass 0, or the mask shader with "isMaskBinarization", and the stencil
    // tests of the mask.
    s32 first = m_Quality + (m_Settings.m_EnablesFastMode ? 1 : 0);
    // TODO: the bright pass's targets, textures and draws.

    // The blur of each size down to the smallest, horizontal then vertical, each a draw of the
    // pass's shader (m_BloomShaders) with that size's m_BlurBuffers; with the smooth filter the
    // passes take the filtered shaders.
    for (s32 level = first; level < 4; level++) {
        // TODO: the two passes of the level (targets m_BlurWorkTargets[level] then
        // m_BlurTargets[level], viewport of their size, the linear sampler).
    }
    // TODO: the sum of the sizes back up and the composite into the frame buffer
    // (setFrameBufferView, m_BloomBlend) when m_EnablesBloom is set.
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
    Params* params = static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Map());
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
            BlurParams* blur = static_cast<BlurParams*>(buffer.m_Buffers[buffer.m_Current].Map());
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
    FillFlushed<Params>(m_ParamBuffer, [](Params* params) { *params = Params(); });
    for (s32 level = 0; level < 4; level++) {
        s32 width = m_Manager->m_Width / (2 << level) / 2 * 2;
        s32 height = m_Manager->m_Height / (2 << level) / 2 * 2;
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            buffer.initialize(memory, sizeof(BlurParams));
            if (dir == 0) {
                FillBlurParams(buffer, level, 1.0f / ((1600u >> (level + 1)) & ~1u), 0.0f);
            } else {
                FillBlurParams(buffer, level, 0.0f, 1.0f / ((900u >> (level + 1)) & ~1u));
            }
        }
    }

    m_HdrBuffer = m_Manager->findColorBuffer("full_r11g11b10");
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    for (s32 i = 0; i < 4; i++) {
        s32 width = (800u >> i) & ~1u;
        s32 height = (450u >> i) & ~1u;
        m_BlurTargets[i].initialize(width, height, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr);
        m_BlurWorkTargets[i].initialize(width, height, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr);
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
    for (s32 level = 0; level < 4; level++) {
        for (s32 dir = 0; dir < 2; dir++) {
            m_BlurBuffers[level][dir].finalize();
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
