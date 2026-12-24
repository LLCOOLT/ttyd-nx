// gfx::SsaoObj, the screen-space ambient occlusion pass: darkens corners and creases.

#include "gfx/ssao_obj.h"

#include "gfx/camera.h"
#include "gfx/extra_materials.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"
#include "fake.h"

namespace gfx {

namespace {

/** No depth test; the stencil test passes where the masked stencil equals `ref` (both faces). */
void SetStencilEqual(nn::gfx::DepthStencilStateInfo& info, u8 readMask, u8 writeMask, u8 ref) {
    info.SetDepthTestEnabled(false);
    info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    info.SetDepthWriteEnabled(false);
    info.SetStencilTestEnabled(true);
    info.SetStencilReadMask(readMask);
    info.SetStencilWriteMask(writeMask);
    nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
    front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
    front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
    front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
    front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
    nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
    back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
    back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
    back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
    back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
    front.SetStencilRef(ref);
    back.SetStencilRef(ref);
}

}  // namespace

SsaoObj::SsaoObj(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Shader = std::make_shared<Shader>("posteft", "ssao");
    m_Shader->selectProgram();
    m_CharaShader = std::make_shared<Shader>("posteft", "ssao");
    m_CharaShader->addOption("only_chara", 1)->selectProgram();
    m_ClearShader = std::make_shared<Shader>("posteft", "clear_ssao");
    m_ClearShader->selectProgram();

    m_Occlusion.initialize(1600, 900, nn::gfx::ImageFormat_R8_Unorm, nullptr, nullptr);
    m_Finalizer += &m_Occlusion;

    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.clear<Params>();
    m_Finalizer += &m_UniformBuffer;

    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); },
        &m_Finalizer);
    // FAKE: FAKE_VALUE has no effect; the states' addresses are computed again after it.
    SsaoObj* self = this;
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer),
        ({ FAKE_VALUE(self); });

    for (s32 i = 0; i < 2; i++) {
        util::InitializeDepthStencilState(
            &self->m_StencilTests[i],
            [i](nn::gfx::DepthStencilStateInfo& info) {
                u8 mask = i == 1 ? 0x48 : 0x40;
                SetStencilEqual(info, mask, mask, mask);
            },
            &m_Finalizer);
    }
    util::InitializeDepthStencilState(
        &m_CharaStencilTest, [](nn::gfx::DepthStencilStateInfo& info) { SetStencilEqual(info, 8, 8, 8); },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_ARStencilTest, [](nn::gfx::DepthStencilStateInfo& info) { SetStencilEqual(info, 0x48, 0, 8); },
        &m_Finalizer);
}

SsaoObj::~SsaoObj() {
    m_Finalizer.finalize();
}

/**
 * Writes the frame's constants: the screen size, what turns a depth back into a position, and the strength of
 * the occlusion.
 */
void SsaoObj::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_UniformBuffer.map<Params>();
    params->m_ScreenSize[0] = m_Manager->m_Width;
    params->m_ScreenSize[1] = m_Manager->m_Height;
    const cam::Projection* projection = m_Camera->m_Projection;
    f32 far = projection->m_Far;
    f32 near = projection->m_Near;
    params->m_DepthScale[0] = (far - near) / (near * far);
    params->m_DepthScale[1] = -1.0f / near;
    nn::util::FloatColumnMajor4x4 proj;
    nn::util::MatrixStore(&proj, m_Camera->m_ProjMtx);
    params->m_ViewScale[0] = -2.0f / proj.m[0][0];
    params->m_ViewScale[1] = -2.0f / proj.m[1][1];
    params->m_ViewOffset[0] = (1.0f - proj.m[2][0]) / proj.m[0][0];
    params->m_ViewOffset[1] = (1.0f - proj.m[2][1]) / proj.m[1][1];
    params->m_Radius = m_Radius;
    params->m_Bias = m_Bias;
    params->m_PowerExponent = m_PowerExponent;
    params->m_Intensity = m_Intensity;
    m_UniformBuffer.unmap();
}

/** Draws the darkening of corners and creases for the main scene. */
void SsaoObj::draw(CommandBuffer& buffer) {
    drawEx(buffer, false);
}

/** Draws the pass: before the reflections, or after them for the after-reflection scene. */
void SsaoObj::drawEx(CommandBuffer& buffer, bool afterReflection) {
    if (!afterReflection) {
        s32 index = buffer.m_Current;
        nn::gfx::ColorTargetView* clearTarget = m_Occlusion.m_Texture->m_Targets.get();
        buffer.m_Buffers[index].ClearColor(clearTarget, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
        m_IsOcclusionCleared = false;
    }
    bool hidden = m_IsHidden;
    if (m_AppliesOnlyToAR && !afterReflection) {
        hidden = true;
    }
    if (!hidden && m_Intensity > 0.001f) {
        nn::gfx::DescriptorSlot normalSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(1);
        nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthSlot();
        nn::gfx::DescriptorSlot albedoSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(0);
        nn::gfx::DescriptorSlot materialSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getColorSlot(2);

        // With the stencil the pass draws into the occlusion over the scene's depth.
        bool usesStencil = true;
        if (m_UsesStencil && m_AppliesOnlyToChara) {
            size_t pass = afterReflection;
            buffer.current().SetDepthStencilState(&m_StencilTests[pass]);
        } else if (afterReflection) {
            buffer.current().SetDepthStencilState(&m_CharaStencilTest);
        } else {
            m_Occlusion.setRenderTarget(buffer, true);
            usesStencil = false;
        }
        if (usesStencil) {
            const nn::gfx::ColorTargetView* target = m_Occlusion.m_Texture->m_Targets.get();
            nn::gfx::DepthStencilView* depth =
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->getDepthBuffer()->m_Targets.get();
            buffer.current().SetRenderTargets(1, &target, depth);
            m_Manager->setScreenViewport(buffer);
        }

        if (!m_UsesStencil && m_AppliesOnlyToChara) {
            m_CharaShader->m_Program->Load(&buffer.current());
            ExtraMaterials* materials = m_Manager->m_Renderer->m_ExtraMaterials.get();
            nn::gfx::GpuAddress address;
            materials->m_Buffer.getGpuAddress(&address);
            s32 index = buffer.m_Current;
            size_t size = materials->getSize();
            buffer.m_Buffers[index].SetUnorderedAccessBuffer(3, nn::gfx::ShaderStage_Pixel, address, size);
        } else {
            m_Shader->m_Program->Load(&buffer.current());
        }
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        {
            nn::gfx::GpuAddress address;
            m_UniformBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
        }
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, normalSlot, m_PointSampler.m_Slot);
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, albedoSlot, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(3, nn::gfx::ShaderStage_Pixel, materialSlot, m_PointSampler.m_Slot);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        buffer.current().SetBlendState(&m_Blend);
        if (usesStencil) {
            buffer.current().SetRasterizerState(&m_Rasterizer);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
            // In the after-reflection pass the characters' occlusion is cleared again where the
            // stencil marks the reflection.
            if (afterReflection && m_UsesStencil && m_AppliesOnlyToChara && m_IsOcclusionCleared) {
                buffer.current().SetDepthStencilState(&m_ARStencilTest);
                m_ClearShader->m_Program->Load(&buffer.current());
                nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
            }
        } else {
            buffer.current().SetDepthStencilState(&m_DepthStencil);
            buffer.current().SetRasterizerState(&m_Rasterizer);
            nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        }
        m_IsOcclusionCleared = true;
        Renderer* renderer = m_Manager->m_Renderer;
        bool chara = m_AppliesOnlyToChara;
        renderer->m_HasSsao = true;
        renderer->m_HasSsaoCharaOnly = chara;
    }
    buffer.current().SetTextureAndSampler(15, nn::gfx::ShaderStage_Pixel, m_Occlusion.m_TextureSlot,
                                          m_Occlusion.m_SamplerSlot);
    buffer.current().SetTextureAndSampler(15, nn::gfx::ShaderStage_Compute, m_Occlusion.m_TextureSlot,
                                          m_Occlusion.m_SamplerSlot);
}

/**
 * EVENT_RESIZE resizes the occlusion texture to the screen size in `arg` (two floats);
 * EVENT_RESET_SCRIPT_SETTINGS resets the intensity.
 */
bool SsaoObj::onEvent(s32 event, const void* arg) {
    switch (event) {
    case Renderer::EVENT_RESIZE: {
        const f32* size = static_cast<const f32*>(arg);
        s32 width = size[0];
        s32 height = size[1];
        ColorBuffer* texture = m_Occlusion.m_Texture.get();
        texture->m_Info->SetWidth(width);
        texture->m_Info->SetHeight(height);
        texture->finalizeTargets();
        texture->Texture::finalize(false);
        texture->m_GpuOffset = texture->create(texture->m_GpuOffset);
        texture->initializeTargets();
        m_Occlusion.m_TextureSlot = m_Occlusion.m_Texture->getSlot();
        m_Occlusion.m_Width = width;
        m_Occlusion.m_Height = height;
        return true;
    }
    case Renderer::EVENT_RESET_SCRIPT_SETTINGS:
        m_Intensity = 1.0f;
        return true;
    }
    return false;
}

/** Exchanges the "ssao" parameters with `archive`. */
void SsaoObj::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Radius = 2.0f;
        m_Bias = 0.5f;
        m_PowerExponent = 5.0f;
        m_AppliesOnlyToChara = false;
        m_UsesStencil = true;
        m_AppliesOnlyToAR = false;
    }
    archive.pushPrefix("ssao");
    bool visible = archive.m_IsReading ? m_IsVisible : !m_IsHidden;
    archive.exchange("visible", &visible, visible);
    archive.exchange("radius", &m_Radius, m_Radius);
    archive.exchange("bias", &m_Bias, m_Bias);
    archive.exchange("power_exponent", &m_PowerExponent, m_PowerExponent);
    archive.exchange("applyOnlyChara", &m_AppliesOnlyToChara, m_AppliesOnlyToChara);
    archive.exchange("applyOnlyAR", &m_AppliesOnlyToAR, m_AppliesOnlyToAR);
    if (archive.m_IsReading) {
        m_IsHidden = !visible;
    }
    archive.popPrefix();
}

}  // namespace gfx
