// gfx::GIVolumes: the volumes of global illumination, kept in 1x1x1 volume textures that the GPU accumulates
// into, with the constant buffers that clear them.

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
        TextureInitArg arg;
        arg.m_MultisampleCount = 1;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_3d;
        arg.m_Format = nn::gfx::ImageFormat_R16_G16_B16_A16_Float;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
        for (std::unique_ptr<Texture>& volume : m_Volumes) {
            Manager* manager = m_Manager;
            volume.reset(new Texture(manager));
            volume->initialize(arg);
        }
        GpuMemory* memory = m_Manager->m_BufferMemory;
        for (s32 i = 0; i < VOLUME_COUNT; i++) {
            m_VolumeBuffers[i].initialize(memory, sizeof(u64), nn::gfx::GpuAccess_Read);
            m_VolumeBuffers[i].clear<u64>();
        }
    }

    {
        Manager* manager = m_Manager;
        TextureInitArg arg;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
        arg.m_MultisampleCount = 1;
        arg.m_Format = nn::gfx::ImageFormat_R16_Float;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
        m_Weight.reset(new Texture(manager));
        m_Weight->initialize(arg);
        m_WeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16), nn::gfx::GpuAccess_Read);
        m_WeightBuffer.clear<u16>();
    }

    {
        Manager* manager = m_Manager;
        TextureInitArg arg;
        arg.m_Width = 1;
        arg.m_Height = 1;
        arg.m_Depth = 1;
        arg.m_MultisampleCount = 1;
        arg.m_ArrayLength = 1;
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_3d;
        arg.m_Format = nn::gfx::ImageFormat_R16_Float;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
        m_DefaultWeight.reset(new Texture(manager));
        m_DefaultWeight->initialize(arg);
        m_DefaultWeightBuffer.initialize(m_Manager->m_BufferMemory, sizeof(u16), nn::gfx::GpuAccess_Read);
        m_DefaultWeightBuffer.fill<u16>([](u16* weight) { *weight = 0x3c00; });
    }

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

/** Hands the object to the manager's delayed deletion. */
bool GIVolumes::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Clears the volumes when a reset was asked for. */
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

/** Whether the probes have their data and textures loaded. */
bool AreProbesLoaded(const GridLightProbe& probes);

/**
 * Copies the cleared volumes to the GPU when they have changed, then binds the volumes for the lighting
 * shaders.
 */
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
            s32 current = buffer.m_Current;
            auto* volume = m_Volumes[i]->m_Texture.get();
            UniformBuffer& source = m_VolumeBuffers[i];
            s32 from = source.m_Current;
            buffer.m_Buffers[current].CopyBufferToImage(volume, &source.m_Buffers[from].m_Buffer, region);
        }
        s32 current = buffer.m_Current;
        auto* defaultWeight = m_DefaultWeight->m_Texture.get();
        s32 from = m_DefaultWeightBuffer.m_Current;
        buffer.m_Buffers[current].CopyBufferToImage(defaultWeight, &m_DefaultWeightBuffer.m_Buffers[from].m_Buffer, region);
        texture.SetWidth(1);
        texture.SetHeight(1);
        texture.SetDepth(1);
        current = buffer.m_Current;
        auto* weightTexture = m_Weight->m_Texture.get();
        from = m_WeightBuffer.m_Current;
        buffer.m_Buffers[current].CopyBufferToImage(weightTexture, &m_WeightBuffer.m_Buffers[from].m_Buffer, region);
        m_IsDirty = false;
    }
    std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
    bool loaded = AreProbesLoaded(*std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes));
    if (!loaded) {
        // Without probes the volumes are read.
        s32 current1 = buffer.m_Current;
        nn::gfx::DescriptorSlot weight = m_Weight->getSlot();
        buffer.m_Buffers[current1].SetTextureAndSampler(16, nn::gfx::ShaderStage_Compute, weight, m_VolumeSampler.m_Slot);
        s32 current2 = buffer.m_Current;
        weight = m_Weight->getSlot();
        buffer.m_Buffers[current2].SetTextureAndSampler(16, nn::gfx::ShaderStage_Pixel, weight, m_VolumeSampler.m_Slot);
        // FAKE: the first volume is written out before the loop.
        {
            s32 current3 = buffer.m_Current;
            weight = m_Volumes[0]->getSlot();
            buffer.m_Buffers[current3].SetTextureAndSampler(17, nn::gfx::ShaderStage_Compute, weight, m_LinearSampler.m_Slot);
            s32 current4 = buffer.m_Current;
            weight = m_Volumes[0]->getSlot();
            buffer.m_Buffers[current4].SetTextureAndSampler(17, nn::gfx::ShaderStage_Pixel, weight, m_LinearSampler.m_Slot);
        }
        for (s32 i = 1; i < VOLUME_COUNT; i++) {
            s32 current3 = buffer.m_Current;
            weight = m_Volumes[i]->getSlot();
            buffer.m_Buffers[current3].SetTextureAndSampler(17 + i, nn::gfx::ShaderStage_Compute, weight, m_LinearSampler.m_Slot);
            s32 current4 = buffer.m_Current;
            weight = m_Volumes[i]->getSlot();
            buffer.m_Buffers[current4].SetTextureAndSampler(17 + i, nn::gfx::ShaderStage_Pixel, weight, m_LinearSampler.m_Slot);
        }
        s32 current5 = buffer.m_Current;
        weight = m_DefaultWeight->getSlot();
        buffer.m_Buffers[current5].SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, weight, m_LinearSampler.m_Slot);
        s32 current6 = buffer.m_Current;
        weight = m_DefaultWeight->getSlot();
        buffer.m_Buffers[current6].SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, weight, m_LinearSampler.m_Slot);
    } else {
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
            s32 current7 = buffer.m_Current;
            nn::gfx::DescriptorSlot shadow = m_DefaultWeight->getSlot();
            buffer.m_Buffers[current7].SetTextureAndSampler(22, nn::gfx::ShaderStage_Compute, shadow, m_LinearSampler.m_Slot);
            s32 current8 = buffer.m_Current;
            shadow = m_DefaultWeight->getSlot();
            buffer.m_Buffers[current8].SetTextureAndSampler(22, nn::gfx::ShaderStage_Pixel, shadow, m_LinearSampler.m_Slot);
        }
    }
    std::shared_ptr<LightProbeManager>(m_Manager->m_LightProbes);
}

/** EVENT_RESET_SCRIPT_SETTINGS and EVENT_LIGHT_PROBES_LOADED ask for the volumes to be cleared. */
bool GIVolumes::onEvent(s32 event, const void* arg) {
    switch (event) {
    case Renderer::EVENT_RESET_SCRIPT_SETTINGS:
    case Renderer::EVENT_LIGHT_PROBES_LOADED:
        m_ResetRequest = 2;
        return true;
    }
    return false;
}

/**
 * Applies the volumes' probe shadow (wld::GfxObj hands it to the "ApplyProbeShadow" and "AR_ApplyProbeShadow"
 * render objects).
 */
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
