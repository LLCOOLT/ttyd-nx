// gfx::GlowFilter.
//
// Lambda numbers: main numbers the element filters of _applyStencilMask $_0-$_1 and the
// constructor's state lambdas $_2-$_5, so the constructor comes after _applyStencilMask here.

#include <cmath>

#include "gfx/camera.h"
#include "gfx/event_filters.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(GlowFilter, m_BloomShaders) == 0x630, "");
static_assert(offsetof(GlowFilter, m_BlurBuffers) == 0x790, "");
static_assert(offsetof(GlowFilter, m_BlurTargets) == 0xd20, "");
static_assert(offsetof(GlowFilter, m_Power) == 0x1234, "");
static_assert(offsetof(GlowFilter, m_StencilWrite) == 0x12e8, "");
static_assert(offsetof(GlowFilter, m_Elements) == 0x1320, "");

namespace {

// Fills both buffers of `buffer` with the 9-tap Gaussian of blur size `level` (the deviation
// doubles with each size) and the tap step.
void FillBlurParams(UniformBuffer& buffer, s32 level, f32 stepX, f32 stepY) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        GlowFilter::BlurParams* params = static_cast<GlowFilter::BlurParams*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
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
        buffer.m_Buffers[buffer.m_Current].m_Buffer.FlushMappedRange(0, buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].m_Buffer.Unmap();
        buffer.m_Current ^= 1;
    }
}

// Hands `camera`'s view to `manager`: its view and projection matrices (mode 0), or its eye
// (mode 1). The scenes do the same (src/gfx/scene_obj.cpp).
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = 0;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        const nn::util::Vector3f& eye = camera->m_View->m_Eye;
        manager->m_ViewMode = 1;
        manager->m_Eye = eye;
    }
}

// Clears a colour buffer to transparent black.
inline void ClearTransparent(CommandBuffer& buffer, const util::TextureSet& target) {
    s32 current = buffer.m_Current;
    nn::gfx::ColorTargetView* view = target.m_Texture->m_Targets.get();
    buffer.m_Buffers[current].ClearColor(view, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
}

// Sets a texture of the pixel stage and its sampler in the buffer `current` of `buffer`. Main reads
// the index first and takes the buffer after the slots.
inline void BindTexture(CommandBuffer& buffer, s32 current, s32 index, const nn::gfx::DescriptorSlot& texture,
                        const nn::gfx::DescriptorSlot& sampler) {
    buffer.m_Buffers[current].SetTextureAndSampler(index, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

}  // namespace

// Draws the glowing shapes of both scenes (the elements whose shapes carry the glow bit of the
// special mask, gfx::util::SetSpecialMaskBit 0x4000) into the mask target, each with its camera's
// constants: the "glow_mask" pass writes white with the shape's texture alpha times its opacity
// and sets the stencil to 1 where it draws (m_StencilWrite). Inlined into draw.
void GlowFilter::_applyStencilMask(CommandBuffer& buffer) {
    if (m_MasksScene) {
        SceneObj* scene = m_Scene;
        scene->waitUpdateTask();
        std::vector<ModelObj*> models = scene->m_Models;
        if (!models.empty()) {
            util::Collect(models, m_Elements[0].get(), static_cast<CollectType>(9), true);
            s32 count = m_Elements[0]->pickup(
                [](const element::Element* e) { return (e->m_FilterFlags & element::Element::FILTER_FLAG_GLOW) != 0; },
                0);
            if (count >= 1) {
                {
                    nn::gfx::GpuAddress address;
                    m_Camera->m_Uniform.getGpuAddress(&address);
                    nn::gfx::CommandBuffer& cmd = buffer.current();
                    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
                    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
                }
                buffer.current().SetBlendState(&m_Blend);
                buffer.current().SetDepthStencilState(&m_StencilWrite);
                // The view the shapes are drawn with.
                {
                    Manager* manager = m_Manager;
                    manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
                }
                m_Manager->m_Renderer->clearDrawCache();
                m_Elements[0]->drawPicked(buffer, 5, 0x21);
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
            }
        }
    }
    if (m_MasksCharaScene) {
        SceneObj* scene = m_CharaScene;
        scene->waitUpdateTask();
        std::vector<ModelObj*> models = scene->m_Models;
        if (!models.empty()) {
            util::Collect(models, m_Elements[1].get(), static_cast<CollectType>(10), true);
            s32 count = m_Elements[1]->pickup(
                [](const element::Element* e) { return (e->m_FilterFlags & element::Element::FILTER_FLAG_GLOW) != 0; },
                0);
            if (count >= 1) {
                {
                    nn::gfx::GpuAddress address;
                    m_CharaCamera->m_Uniform.getGpuAddress(&address);
                    nn::gfx::CommandBuffer& cmd = buffer.current();
                    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
                    cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
                }
                buffer.current().SetBlendState(&m_Blend);
                buffer.current().SetDepthStencilState(&m_StencilWrite);
                m_Manager->m_Renderer->clearDrawCache();
                m_Elements[1]->drawPicked(buffer, 5, 0x21);
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
            }
        }
    }
}

// Draws the glow source ("glow"): the frame's colour times the mask's alpha where the stencil is 1,
// into the HDR buffer. Inlined into draw at link time (the name is invented).
void GlowFilter::_drawGlowSource(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    nn::gfx::DescriptorSlot frame = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
    const nn::gfx::ColorTargetView* target = m_HdrBuffer->m_Targets.get();
    nn::gfx::DepthStencilView* depth =
        std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getDepthBuffer()->m_Targets.get();
    buffer.current().SetRenderTargets(1, &target, depth);
    m_Manager->setScreenViewport(buffer);
    BindTexture(buffer, buffer.m_Current, 0, frame, m_PointSampler.m_Slot);
    ColorBuffer* maskBuffer = m_LdrBuffer;
    s32 current = buffer.m_Current;
    nn::gfx::DescriptorSlot mask = maskBuffer->getSlot();
    buffer.m_Buffers[current].SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, mask, m_LinearSampler.m_Slot);
    m_GlowShader->m_Program->Load(&buffer.current());
    buffer.current().SetDepthStencilState(&m_StencilTest);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
}

// 0x71009f3f58
GlowFilter::GlowFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    for (s32 i = 0; i < 10; i++) {
        m_BloomShaders[i] = std::make_shared<Shader>("posteft", "bloom");
        m_BloomShaders[i]->addOption("shader_pass", i);
        m_BloomShaders[i]->addOption("is_mask_binarization", 0);
        m_BloomShaders[i]->selectProgram();
    }
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    m_GlowShader = std::make_shared<Shader>("filter", "glow");
    m_GlowShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, sizeof(Params));
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        *static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map()) = Params();
        m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.FlushMappedRange(0, m_ParamBuffer.m_Size);
        m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Unmap();
        m_ParamBuffer.m_Current ^= 1;
    }
    #pragma clang loop unroll(disable)
    for (s32 level = 0; level < 4; level++) {
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            buffer.initialize(memory, sizeof(BlurParams));
            if (dir == 0) {
                FillBlurParams(buffer, level, 1.0f / (1600 >> (level + 1)), 0.0f);
            } else {
                FillBlurParams(buffer, level, 0.0f, 1.0f / (900 >> (level + 1)));
            }
        }
    }

    m_HdrBuffer = m_Manager->findColorBuffer("full_r11g11b10");
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    for (s32 i = 0; i < 4; i++) {
        m_BlurTargets[i].initialize(800 >> i, 450 >> i, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr, nullptr);
        m_BlurWorkTargets[i].initialize(800 >> i, 450 >> i, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr, nullptr);
    }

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
        &m_StencilTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_GlowBlend, 0xb, 1, 0xf, false);
    util::InitializeBlendState(&m_CopyBlend, 2, 1, 0xf, false);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); });

    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "GlowFilter";
    m_Elements[0].reset(new element::Manager(arg));
    m_Elements[1].reset(new element::Manager(arg));
    m_Quality = 1;
}

// 0x71009f4fc0
GlowFilter::~GlowFilter() {
    m_PointSampler.finalize();
    util::FinalizeBlendState(&m_GlowBlend);
    util::FinalizeBlendState(&m_CopyBlend);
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

// 0x71009f5ac8
// The glow: the frame's colour under the glowing shapes' mask, blurred at each blur size from
// m_Quality to the smallest, combined back up keeping the larger of each pair of sizes, and added
// over the shared frame buffer. It runs after the post processing, on the LDR colours. The
// passes are gfx::post::Bloom's with the bright pass replaced by the mask.
// Stays U (same size): the null path of the shared frame buffer's slot copy is placed after the
// other one, and the end of the loop over the sizes takes other scratch registers.
void GlowFilter::draw(CommandBuffer& buffer) {
    const int barrier = NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT;
    // Clears the glow source and every blur target.
    {
        s32 current = buffer.m_Current;
        nn::gfx::ColorTargetView* view = m_HdrBuffer->m_Targets.get();
        buffer.m_Buffers[current].ClearColor(view, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    for (s32 i = 0; i < 4; i++) {
        ClearTransparent(buffer, m_BlurTargets[i]);
    }
    for (s32 i = 0; i < 4; i++) {
        ClearTransparent(buffer, m_BlurWorkTargets[i]);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetRasterizerState(&m_Rasterizer);

    // The mask goes into the LDR buffer with the shared frame buffer's depth, so the scene in
    // front of a glowing shape hides it.
    nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
    {
        const nn::gfx::ColorTargetView* target = m_LdrBuffer->m_Targets.get();
        nn::gfx::DepthStencilView* depth =
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getDepthBuffer()->m_Targets.get();
        buffer.current().SetRenderTargets(1, &target, depth);
        m_Manager->setScreenViewport(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        _applyStencilMask(buffer);
    }

    _drawGlowSource(buffer);
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_ParamBuffer.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    }

    // The source halved into each blur size in turn (pass 6, a bilinear copy).
    m_BloomShaders[6]->m_Program->Load(&buffer.current());
    for (s32 level = m_Quality; level < 4; level++) {
        nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
        nn::gfx::ColorTargetView* view = m_BlurTargets[level].m_Texture->m_Targets.get();
        buffer.current().ClearColor(view, 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
        buffer.current().SetRenderTargets(1, &view, nullptr);
        m_Manager->setViewport(buffer, m_BlurTargets[level].m_Width, m_BlurTargets[level].m_Height);
        if (level == m_Quality) {
            nn::gfx::DescriptorSlot source = m_HdrBuffer->getSlot();
            BindTexture(buffer, buffer.m_Current, 0, nn::gfx::DescriptorSlot(source), m_LinearSampler.m_Slot);
        } else {
            BindTexture(buffer, buffer.m_Current, 0, m_BlurTargets[level - 1].m_TextureSlot,
                        m_BlurTargets[level - 1].m_SamplerSlot);
        }
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    // From the smallest size up: the separable blur of the size (pass 4, 9 taps, for the two
    // largest sizes, pass 5, 13 taps, for the others; horizontal into the work target, vertical
    // back), then the size times m_Power (pass 8) into the next larger one, which keeps the larger
    // of both (m_GlowBlend).
    for (s32 level = 3; level >= m_Quality; level--) {
        util::TextureSet& target = m_BlurTargets[level];
        util::TextureSet& work = m_BlurWorkTargets[level];
        m_Manager->setViewport(buffer, target.m_Width, target.m_Height);
        if (level > 1) {
            m_BloomShaders[5]->m_Program->Load(&buffer.current());
        } else {
            m_BloomShaders[4]->m_Program->Load(&buffer.current());
        }
        buffer.current().SetBlendState(&m_Blend);
        for (s32 dir = 0; dir < 2; dir++) {
            util::TextureSet& from = dir == 0 ? target : work;
            util::TextureSet& to = dir == 0 ? work : target;
            nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
            const nn::gfx::ColorTargetView* view = to.m_Texture->m_Targets.get();
            buffer.current().SetRenderTargets(1, &view, nullptr);
            BindTexture(buffer, buffer.m_Current, 0, from.m_TextureSlot, from.m_SamplerSlot);
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress address;
            m_BlurBuffers[level][dir].getGpuAddress(&address);
            buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(BlurParams));
            buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, sizeof(BlurParams));
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        const s32 next = level - 1;
        if (level == m_Quality) {
            break;
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
        util::TextureSet& larger = m_BlurTargets[next];
        m_Manager->setViewport(buffer, larger.m_Width, larger.m_Height);
        m_BloomShaders[8]->m_Program->Load(&buffer.current());
        {
            const nn::gfx::ColorTargetView* view = larger.m_Texture->m_Targets.get();
            buffer.current().SetRenderTargets(1, &view, nullptr);
        }
        buffer.current().SetBlendState(&m_GlowBlend);
        BindTexture(buffer, buffer.m_Current, 0, target.m_TextureSlot, target.m_SamplerSlot);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    // The composite: the largest size added over the shared frame buffer times the blend factor
    // (pass 9 writes it as the alpha, and m_CopyBlend adds the source times its alpha).
    nvnCommandBufferBarrier(buffer.currentNvn(), barrier);
    buffer.current().SetBlendState(&m_CopyBlend);
    m_Manager->setSharedFrameBufferView(buffer);
    m_BloomShaders[9]->m_Program->Load(&buffer.current());
    const util::TextureSet& result = m_BlurTargets[m_Quality];
    BindTexture(buffer, buffer.m_Current, 0, result.m_TextureSlot, result.m_SamplerSlot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

bool GlowFilter::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        const nn::util::Float2* size = static_cast<const nn::util::Float2*>(arg);
        s32 screenWidth = size->x;
        s32 screenHeight = size->y;
        for (s32 i = 0; i < 4; i++) {
            s32 width = screenWidth / (2 << i);
            s32 height = screenHeight / (2 << i);
            m_BlurTargets[i].resize(width, height);
            m_BlurWorkTargets[i].resize(width, height);
        }
    }
    return event == 0;
}

void GlowFilter::calc() {
    ScreenSpaceObj::calc();
    SetElementView(m_Elements[0].get(), m_CharaCamera, true);
    SetElementView(m_Elements[1].get(), m_Camera, false);
    m_ParamBuffer.m_Current ^= 1;
    for (auto& sizes : m_BlurBuffers) {
        for (UniformBuffer& buffer : sizes) {
            buffer.m_Current ^= 1;
        }
    }
    Params* params = static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].m_Buffer.Map());
    params->m_Values[1] = m_Power;
    params->m_Values[4] = m_BlendFactor;
    params->m_Values[5] = 1.0f;
    m_ParamBuffer.unmap();
    for (s32 level = 0; level < 4; level++) {
        s32 width = m_Manager->m_Width / (2 << level);
        s32 height = m_Manager->m_Height / (2 << level);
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

void GlowFilter::exchangeParams(ParamArchive& archive) {}

}  // namespace gfx
