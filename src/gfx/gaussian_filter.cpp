// gfx::GaussianFilter.

#include "gfx/gaussian_filter.h"

#include <cstring>

#include "gfx/manager.h"
#include "gfx/texture.h"

namespace gfx {

// 0x71009d414c
GaussianFilter::GaussianFilter(Manager& manager) {
    m_Selector.initialize("filter", 6, "gaussianFilter");
    for (s32 type = 0; type < TYPE_COUNT; type++) {
        for (s32 phase = 0; phase < PHASE_COUNT; phase++) {
            // FAKE: the phase's set picked by a select instead of a pointer array, so the member address is
            // formed after the shader is made (docs/FAKES.md).
            ShaderSet& set = phase == 0 ? m_Phase0 : phase == 1 ? m_Phase1 : m_Phase2;
            set.m_Shaders[type] = std::make_shared<Shader>("filter", "gaussianFilter_cs");
            std::shared_ptr<Shader>& shader = set.m_Shaders[type];
            shader->addOption("type", type);
            shader->addOption("phase", phase);
            shader->selectProgram();
        }
    }
    // FAKE: m_Work's address through a byte offset so its GEP is made here, not hoisted to the entry
    // (docs/FAKES.md).
    util::TextureSet* workSet = reinterpret_cast<util::TextureSet*>(reinterpret_cast<uintptr_t>(this) + 0x1b8);
    GpuMemory* bufferMemory = manager.m_BufferMemory;
    m_ParamBuffer.initialize(bufferMemory, sizeof(Params));
    m_ParamBuffer.clear<Params>();
    m_LateParamBuffer.initialize(bufferMemory, sizeof(Params));
    m_LateParamBuffer.clear<Params>();
    workSet->initialize(1, 1, nn::gfx::ImageFormat_R16_G16_B16_A16_Float, nullptr,
                      [](nn::gfx::SamplerInfo& info) {
                          info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
                          info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                          info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                          info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
                      });
    // The compute passes write the work texture as an image.
    ColorBuffer* work = workSet->m_Texture.get();
    work->m_HasImageSlots = true;
    if (work->m_ImageSlots.empty() && work->m_ViewCount != 0) {
        work->m_ImageSlots.resize(work->m_ViewCount);
        for (s32 i = 0; i < work->m_ViewCount; i++) {
            work->m_ImageSlots[i] = work->m_Manager->registerImage(&work->m_Views[i]);
        }
    }
}

// 0x71009d4788
// TODO: stays U: main rematerialises the members' addresses for their destructors, ours keeps
// them in saved registers.
GaussianFilter::~GaussianFilter() {
    m_Work.finalize();
    m_ParamBuffer.finalize();
    m_LateParamBuffer.finalize();
}

// 0x71009d4b00
// TODO: stays U: only the register of the last flushed buffer differs (x20 here, x19 in main;
// flushing through a local buffer reference does not change it).
void GaussianFilter::updateParams(f32 width, f32 height) {
    Params* params = m_ParamBuffer.map<Params>();
    std::memcpy(params->m_Weights, m_Weights, sizeof(m_Weights));
    for (s32 i = 0; i < WEIGHT_COUNT; i++) {
        params->m_WeightVecs[i] = {m_Weights[i], 0.0f, 0.0f, 0.0f};
    }
    params->m_TexelStep[0] = 1.0f / width;
    params->m_TexelStep[1] = 0.0f;
    params->m_InvSize[0] = 1.0f / width;
    params->m_InvSize[1] = 1.0f / height;
    params->m_Spread = m_Spread;
    params->m_Radius = m_Radius;
    params->m_Param108 = m_Param3d0;
    params->m_Param10c = m_Param3d4;
    params->m_Scale = 1.0f;
    m_ParamBuffer.unmap();

    params = m_LateParamBuffer.map<Params>();
    std::memcpy(params->m_Weights, m_Weights, sizeof(m_Weights));
    for (s32 i = 0; i < WEIGHT_COUNT; i++) {
        params->m_WeightVecs[i] = {m_Weights[i], 0.0f, 0.0f, 0.0f};
    }
    params->m_TexelStep[0] = 0.0f;
    params->m_TexelStep[1] = 1.0f / height;
    params->m_InvSize[0] = 1.0f / width;
    params->m_InvSize[1] = 1.0f / height;
    params->m_Spread = m_Spread;
    params->m_Radius = m_LateRadius;
    params->m_Param108 = m_Param3d0;
    params->m_Param10c = m_Param3d4;
    params->m_Scale = m_LateScale;
    m_LateParamBuffer.unmap();
}

// Not a function of its own in main (inlined at link time).
void GaussianFilter::loadProgram(CommandBuffer& buffer, s32 type, s32 phase, bool usesRangeCheck,
                                 bool usesDistanceFade, bool usesHalfBlur) const {
    s32 options[5] = {type, phase, usesRangeCheck, usesDistanceFade, usesHalfBlur};
    m_Selector.find(options, 5)->m_Program->Load(&buffer.current());
}

// 0x71009d4de8
// TODO: stays U: main loads the command buffer's index for the first call after the shader's
// pointer, ours before it (the first four instructions and the frame offsets follow from it).
void GaussianFilter::blur(CommandBuffer& buffer, s32 type, nn::gfx::DescriptorSlot source,
                          nn::gfx::DescriptorSlot sourceB) {
    nn::g3d::ResShaderProgram* program = m_Phase2.m_Shaders[static_cast<u32>(type)]->m_Program;
    program->Load(&buffer.m_Buffers[buffer.m_Current]);
    nn::gfx::DescriptorSlot image = m_Work.m_Texture->getImageSlot(0);
    buffer.current().SetImage(0, nn::gfx::ShaderStage_Compute, image);
    nn::gfx::DescriptorSlot sampler = m_Work.m_SamplerSlot;
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Compute, source, sampler);
    buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Compute, sourceB, sampler);
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_ParamBuffer.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_ParamBuffer.m_Size);
    }
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = m_ParamBuffer.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address, m_ParamBuffer.m_Size);
    }
    buffer.current().Dispatch(1, 1, 1);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    nn::gfx::DescriptorSlot result = m_Work.m_Texture->getSlot();
    s32 current = buffer.m_Current;
    buffer.m_Buffers[current].SetTextureAndSampler(3, nn::gfx::ShaderStage_Vertex, result, sampler);
}

}  // namespace gfx
