// gfx::SsaoObj.

#include "gfx/ssao_obj.h"

#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/util/state.h"

namespace gfx {

namespace {

// No depth test; the stencil test passes where the masked stencil equals `ref` (both faces).
void SetStencilEqual(nn::gfx::DepthStencilStateInfo& info, u8 readMask, u8 writeMask, u8 ref) {
    info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
    info.SetDepthTestEnabled(false);
    info.SetDepthWriteEnabled(false);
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
    info.SetStencilTestEnabled(true);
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

    m_Occlusion.initialize(1600, 900, nn::gfx::ImageFormat_R8_Unorm, nullptr);
    m_Finalizer += &m_Occlusion;

    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.clear<Params>();
    m_Finalizer += &m_UniformBuffer;

    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); },
        &m_Finalizer);
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);

    for (s32 i = 0; i < 2; i++) {
        util::InitializeDepthStencilState(
            &m_StencilTests[i],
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

bool SsaoObj::onEvent(s32 event, const void* arg) {
    switch (event) {
    case 0: {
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
    case 1:
        m_Intensity = 1.0f;
        return true;
    }
    return false;
}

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
