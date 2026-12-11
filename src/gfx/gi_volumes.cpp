// gfx::GIVolumes.

#include "gfx/gi_volumes.h"

#include <cstring>

#include "gfx/manager.h"

namespace gfx {

// 0x71003821a8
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
        TextureInitArg arg;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_Format = nn::gfx::ImageFormat_R16_G16_B16_A16_Float;
        arg.m_GpuAccessFlags = 0x20;
        arg.m_MemoryIndex = 2;
        arg.m_TileMode = 3;
        arg.m_MultisampleCount = 1;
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
        TextureInitArg arg;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_Format = nn::gfx::ImageFormat_R16_Float;
        arg.m_GpuAccessFlags = 0x20;
        arg.m_MemoryIndex = 2;
        arg.m_TileMode = 2;
        arg.m_MultisampleCount = 1;
        m_Weight.reset(new Texture(m_Manager));
        m_Weight->initialize(arg);
    }
    m_WeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16));
    m_WeightBuffer.clear<u16>();

    {
        TextureInitArg arg;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_Format = nn::gfx::ImageFormat_R16_Float;
        arg.m_GpuAccessFlags = 0x20;
        arg.m_MemoryIndex = 2;
        arg.m_TileMode = 3;
        arg.m_MultisampleCount = 1;
        m_DefaultWeight.reset(new Texture(m_Manager));
        m_DefaultWeight->initialize(arg);
    }
    m_DefaultWeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16));
    m_DefaultWeightBuffer.fill<u16>([](u16* weight) { *weight = 0x3c00; });

    m_ResetRequest = 2;
    m_IsDirty = true;
}

// 0x7100382ef4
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
            buffer.m_Buffers[buffer.m_Current].m_Buffer.Unmap();
        }
        m_ResetRequest = 0;
        m_IsDirty = true;
    }
}

// The probes have their data and textures loaded (src/unknown/71003b9134.cpp). The callers read
// the flag through a copy of the manager's shared pointer.
bool AreProbesLoaded(const GridLightProbe& probes);

// 0x7100383490
void GIVolumes::draw(CommandBuffer& buffer) {
    if (m_IsDirty) {
        nn::gfx::BufferTextureCopyRegion region;
        region.SetDefault();
        region.SetBufferImageWidth(0);
        region.SetBufferImageHeight(0);
        nn::gfx::TextureCopyRegion& texture = region.EditTextureCopyRegion();
        texture.SetWidth(1);
        texture.SetHeight(1);
        texture.SetDepth(1);
        for (s32 i = 0; i < VOLUME_COUNT; i++) {
            UniformBuffer& source = m_VolumeBuffers[i];
            buffer.current().CopyBufferToImage(m_Volumes[i]->m_Texture.get(), &source.m_Buffers[source.m_Current].m_Buffer,
                                               region);
        }
        buffer.current().CopyBufferToImage(m_DefaultWeight->m_Texture.get(),
                                           &m_DefaultWeightBuffer.m_Buffers[m_DefaultWeightBuffer.m_Current].m_Buffer, region);
        texture.SetWidth(1);
        texture.SetHeight(1);
        texture.SetDepth(1);
        buffer.current().CopyBufferToImage(m_Weight->m_Texture.get(), &m_WeightBuffer.m_Buffers[m_WeightBuffer.m_Current].m_Buffer,
                                           region);
        m_IsDirty = false;
    }
    std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
    bool loaded = AreProbesLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
    if (!loaded) {
        // Without probes the volumes are read.
        nn::gfx::DescriptorSlot weight = m_Weight->getSlot();
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Compute, weight, m_VolumeSampler.m_Slot);
        weight = m_Weight->getSlot();
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Pixel, weight, m_VolumeSampler.m_Slot);
        for (s32 i = 0; i < VOLUME_COUNT; i++) {
            nn::gfx::DescriptorSlot volume = m_Volumes[i]->getSlot();
            buffer.current().SetTextureAndSampler(17 + i, nn::gfx::ShaderStage_Compute, volume, m_LinearSampler.m_Slot);
            volume = m_Volumes[i]->getSlot();
            buffer.current().SetTextureAndSampler(17 + i, nn::gfx::ShaderStage_Pixel, volume, m_LinearSampler.m_Slot);
        }
        nn::gfx::DescriptorSlot shadow = m_DefaultWeight->getSlot();
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadow, m_LinearSampler.m_Slot);
        shadow = m_DefaultWeight->getSlot();
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadow, m_LinearSampler.m_Slot);
        return;
    }

    nn::gfx::DescriptorSlot offsets =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("yoffsets");
    nn::gfx::DescriptorSlot axis0 =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("axis0");
    nn::gfx::DescriptorSlot axis1 =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("axis1");
    nn::gfx::DescriptorSlot axis2 =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("axis2");
    nn::gfx::DescriptorSlot axis3 =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("axis3");
    nn::gfx::DescriptorSlot shadowLight =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("shadowLight");
    if (offsets.IsValid()) {
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Compute, offsets, m_VolumeSampler.m_Slot);
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Pixel, offsets, m_VolumeSampler.m_Slot);
    }
    if (axis0.IsValid()) {
        buffer.current().SetTextureAndSampler(17, nn::gfx::ShaderStage_Compute, axis0, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(17, nn::gfx::ShaderStage_Pixel, axis0, m_LinearSampler.m_Slot);
    }
    if (axis1.IsValid()) {
        buffer.current().SetTextureAndSampler(18, nn::gfx::ShaderStage_Compute, axis1, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(18, nn::gfx::ShaderStage_Pixel, axis1, m_LinearSampler.m_Slot);
    }
    if (axis2.IsValid()) {
        buffer.current().SetTextureAndSampler(19, nn::gfx::ShaderStage_Compute, axis2, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(19, nn::gfx::ShaderStage_Pixel, axis2, m_LinearSampler.m_Slot);
    }
    if (axis3.IsValid()) {
        buffer.current().SetTextureAndSampler(20, nn::gfx::ShaderStage_Compute, axis3, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(20, nn::gfx::ShaderStage_Pixel, axis3, m_LinearSampler.m_Slot);
    }
    if (shadowLight.IsValid()) {
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadowLight, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadowLight, m_LinearSampler.m_Slot);
    } else {
        nn::gfx::DescriptorSlot shadow = m_DefaultWeight->getSlot();
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadow, m_LinearSampler.m_Slot);
        shadow = m_DefaultWeight->getSlot();
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadow, m_LinearSampler.m_Slot);
    }
    std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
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

// 0x710038409c
void GIVolumes::applyProbeShadow(CommandBuffer& buffer) {
    std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
    bool loaded = AreProbesLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
    if (!loaded) {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot shadow = m_DefaultWeight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadow, m_LinearSampler.m_Slot);
        index = buffer.m_Current;
        shadow = m_DefaultWeight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadow, m_LinearSampler.m_Slot);
        return;
    }
    nn::gfx::DescriptorSlot offsets =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("yoffsets");
    nn::gfx::DescriptorSlot shadowLight =
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes)->findLevelTexture("shadowLight");
    if (offsets.IsValid()) {
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Compute, offsets, m_VolumeSampler.m_Slot);
        buffer.current().SetTextureAndSampler(16, nn::gfx::ShaderStage_Pixel, offsets, m_VolumeSampler.m_Slot);
    } else {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot weight = m_Weight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(16, nn::gfx::ShaderStage_Compute, weight, m_VolumeSampler.m_Slot);
        index = buffer.m_Current;
        weight = m_Weight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(16, nn::gfx::ShaderStage_Pixel, weight, m_VolumeSampler.m_Slot);
    }
    if (shadowLight.IsValid()) {
        std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadowLight, m_LinearSampler.m_Slot);
        buffer.current().SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadowLight, m_LinearSampler.m_Slot);
    } else {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot shadow = m_DefaultWeight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadow, m_LinearSampler.m_Slot);
        index = buffer.m_Current;
        shadow = m_DefaultWeight->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadow, m_LinearSampler.m_Slot);
    }
}

}  // namespace gfx
