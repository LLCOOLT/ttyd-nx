// gfx::GIVolumes.

#include "gfx/gi_volumes.h"

#include <cstring>

#include "gfx/manager.h"

namespace gfx {

GIVolumes::GIVolumes(Manager& manager) : RenderObj(manager) {
    m_LinearSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    m_PointSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
    });
    m_VolumeSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });

    {
        TextureInitArg arg = {1, 1, 1, 1, nn::gfx::ImageFormat_R16_G16_B16_A16_Float, 0x20, 2, 3, 1};
        for (s32 i = 0; i < VOLUME_COUNT; i++) {
            m_Volumes[i].reset(new Texture(m_Manager));
            m_Volumes[i]->initialize(arg);
        }
    }
    GpuMemory* memory = m_Manager->m_BufferMemory;
    for (s32 i = 0; i < VOLUME_COUNT; i++) {
        m_VolumeBuffers[i].initialize(memory, sizeof(u64));
        m_VolumeBuffers[i].clear<u64>();
    }

    {
        TextureInitArg arg = {1, 1, 1, 1, nn::gfx::ImageFormat_R16_Float, 0x20, 2, 2, 1};
        m_Weight.reset(new Texture(m_Manager));
        m_Weight->initialize(arg);
    }
    m_WeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16));
    m_WeightBuffer.clear<u16>();

    {
        TextureInitArg arg = {1, 1, 1, 1, nn::gfx::ImageFormat_R16_Float, 0x20, 2, 3, 1};
        m_DefaultWeight.reset(new Texture(m_Manager));
        m_DefaultWeight->initialize(arg);
    }
    m_DefaultWeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16));
    m_DefaultWeightBuffer.fill<u16>([](u16* weight) { *weight = 0x3c00; });

    m_ResetRequest = 2;
    m_IsDirty = true;
}

GIVolumes::~GIVolumes() {
    for (std::unique_ptr<Texture>& volume : m_Volumes) {
        volume->finalize(true);
        volume.reset();
    }
    for (UniformBuffer& buffer : m_VolumeBuffers) {
        buffer.finalize();
    }
    m_Weight->finalize(true);
    m_Weight.reset();
    m_WeightBuffer.finalize();
    m_DefaultWeight->finalize(true);
    m_DefaultWeight.reset();
    m_DefaultWeightBuffer.finalize();
    m_LinearSampler.finalize();
    m_PointSampler.finalize();
    m_VolumeSampler.finalize();
}

bool GIVolumes::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void GIVolumes::calc() {
    if (m_ResetRequest > 0) {
        for (s32 i = 0; i < VOLUME_COUNT; i++) {
            UniformBuffer& buffer = m_VolumeBuffers[i];
            std::memset(buffer.map<void>(), 0, buffer.m_Size);
            buffer.m_Buffers[buffer.m_Current].Unmap();
        }
        m_ResetRequest = 0;
        m_IsDirty = true;
    }
}

bool GIVolumes::onEvent(s32 event, const void* arg) {
    switch (event) {
    case 1:
    case 2:
        m_ResetRequest = 2;
        return true;
    }
    return false;
}

}  // namespace gfx
