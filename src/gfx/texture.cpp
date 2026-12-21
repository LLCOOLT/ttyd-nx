// gfx::Texture.

#include "gfx/texture.h"

#include <cstring>
#include "gfx/command_buffer.h"
#include "gfx/manager.h"

namespace gfx {

void Texture::initialize(const TextureInitArg& arg) {
    std::memset(m_DebugLabel, 0, sizeof(m_DebugLabel));
    m_MemoryIndex = arg.m_MemoryIndex;
    m_Memory = nullptr;
    m_Info.reset(new nn::gfx::TextureInfo());
    nn::gfx::TextureInfo* info = m_Info.get();
    info->SetDefault();
    info->SetWidth(arg.m_Width);
    info->SetHeight(arg.m_Height);
    info->SetDepth(arg.m_Depth);
    info->SetGpuAccessFlags(arg.m_GpuAccessFlags);
    info->SetTileMode(arg.m_TileMode);
    info->SetArrayLength(arg.m_ArrayLength);
    info->SetImageFormat(arg.m_Format);
    info->SetMultisampleCount(arg.m_MultisampleCount);
    m_Width = m_Info->GetWidth();
    m_Height = m_Info->GetHeight();
    m_GpuOffset = create(~0ull);
    // FAKE: one more IR instruction (71, over the 70 of ThinLTO's second-level import limit), so that
    // modules that import an inline caller (gfx::post::DofBuffer's constructor) do not import this
    // function too: main's wld::GfxObj::initialize reloads the argument after the call.
    FAKE_BARRIER();
}

void Texture::initialize(const TextureInitArg& arg, GpuMemory* memory) {
    std::memset(m_DebugLabel, 0, sizeof(m_DebugLabel));
    m_MemoryIndex = arg.m_MemoryIndex;
    m_Memory = nullptr;
    m_Info.reset(new nn::gfx::TextureInfo());
    nn::gfx::TextureInfo* info = m_Info.get();
    info->SetDefault();
    info->SetWidth(arg.m_Width);
    info->SetHeight(arg.m_Height);
    info->SetDepth(arg.m_Depth);
    info->SetGpuAccessFlags(arg.m_GpuAccessFlags);
    info->SetTileMode(arg.m_TileMode);
    info->SetArrayLength(arg.m_ArrayLength);
    info->SetImageFormat(arg.m_Format);
    info->SetMultisampleCount(arg.m_MultisampleCount);
    m_Width = m_Info->GetWidth();
    m_Height = m_Info->GetHeight();
    m_Memory = memory;
    m_MemoryIndex = -1;
    m_GpuOffset = create(~0ull);
}

// 0x710024f058
u64 Texture::create(u64 offset) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    s32 arrayLength = m_Info->GetArrayLength();
    // TODO: the low bits of the word at TextureInfo + 0xc pick whether the texture has the
    // second set of views (m_ArrayViews); which field it is is not settled.
    bool hasArrayViews = (m_Info->GetImageFormat() & 7) != 0;
    s32 targetCount = arrayLength > 1 ? arrayLength + 1 : 1;
    m_Texture.reset(new nn::gfx::Texture());
    GpuMemory* memory = m_Memory;
    if (m_MemoryIndex != -1) {
        memory = m_Manager->m_Memories[m_MemoryIndex];
    }
    size_t size = nn::gfx::Texture::CalculateMipDataSize(device, *m_Info);
    size_t alignment = nn::gfx::Texture::CalculateMipDataAlignment(device, *m_Info);
    if (offset == ~0ull) {
        offset = memory->allocate(alignment, size);
    }
    m_Texture->Initialize(device, *m_Info, &memory->m_Pool, offset, size);
    // TODO: main reads the u16 at TextureInfo + 0x06 (m_MultisampleCount here) as the number of
    // views, and the byte at + 0x01 (m_TileMode) as the storage dimension below; the TextureInfo
    // field names may be off.
    m_ViewCount = m_Info->GetMultisampleCount() != 0 ? m_Info->GetMultisampleCount() : 1;
    m_Views.reset(new nn::gfx::TextureView[m_ViewCount]);
    if (hasArrayViews) {
        m_ArrayViews.reset(new nn::gfx::TextureView[m_ViewCount]);
    }
    nn::gfx::TextureViewInfo viewInfo = {};
    viewInfo.SetDefault();
    viewInfo.EditSubresourceRange().EditArrayRange().SetBaseArrayIndex(0);
    viewInfo.EditSubresourceRange().EditArrayRange().SetArrayLength(1);
    s32 dimension = m_Info->GetTileMode();
    if (dimension == nn::gfx::ImageStorageDimension_1d) {
        viewInfo.SetImageDimension(nn::gfx::ImageDimension_1d);
    } else if (dimension == nn::gfx::ImageStorageDimension_2d) {
        if (targetCount > 1) {
            viewInfo.SetImageDimension(nn::gfx::ImageDimension_2dArray);
            viewInfo.EditSubresourceRange().EditArrayRange().SetArrayLength(m_Info->GetArrayLength());
        } else {
            viewInfo.SetImageDimension(nn::gfx::ImageDimension_2d);
        }
    } else if (dimension == nn::gfx::ImageStorageDimension_3d) {
        viewInfo.SetImageDimension(nn::gfx::ImageDimension_3d);
    }
    viewInfo.SetImageFormat(m_Info->GetImageFormat());
    viewInfo.SetTexturePtr(m_Texture.get());
    // One view per mip level, each of the levels from it down.
    for (s32 i = 0; i < m_ViewCount; i++) {
        viewInfo.EditSubresourceRange().EditMipRange().SetMinMipLevel(i);
        viewInfo.EditSubresourceRange().EditMipRange().SetMipCount(m_ViewCount - i);
        m_Views[i].Initialize(device, viewInfo);
    }
    if (hasArrayViews) {
        viewInfo.SetDepthStencilTextureMode(nn::gfx::DepthStencilFetchMode_StencilIndex);
        for (s32 i = 0; i < m_ViewCount; i++) {
            viewInfo.EditSubresourceRange().EditMipRange().SetMinMipLevel(i);
            viewInfo.EditSubresourceRange().EditMipRange().SetMipCount(m_ViewCount - i);
            m_ArrayViews[i].Initialize(device, viewInfo);
        }
    }
    m_TargetCount = targetCount;
    m_ViewSlots.resize(m_ViewCount);
    for (s32 i = 0; i < m_ViewCount; i++) {
        m_ViewSlots[i] = m_Manager->registerTextureView(&m_Views[i]);
    }
    if (!hasArrayViews) {
        m_ArrayViewSlots.clear();
    } else {
        m_ArrayViewSlots.resize(m_ViewCount);
        for (s32 i = 0; i < m_ViewCount; i++) {
            m_ArrayViewSlots[i] = m_Manager->registerTextureView(&m_ArrayViews[i]);
        }
    }
    if (m_HasImageSlots) {
        m_HasImageSlots = true;
        if (m_ImageSlots.empty() && m_ViewCount != 0) {
            m_ImageSlots.resize(m_ViewCount);
            for (s32 i = 0; i < m_ViewCount; i++) {
                m_ImageSlots[i] = m_Manager->registerImage(&m_Views[i]);
            }
        }
    }
    if (m_DebugLabel[0] != '\0') {
        nvnTextureSetDebugLabel(m_Texture->ToData()->pNvnTexture, m_DebugLabel);
    }
    return offset;
}

// Takes the image slot of `slot` back: its index is read from the pool under the descriptor lock,
// and the slot's bit cleared under it again. Only Texture::finalize uses it (inlined there).
inline void Manager::unregisterImage(const nn::gfx::DescriptorSlot& slot) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    s32 index = m_TexturePool.GetDescriptorSlotIndex(slot);
    std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
    m_TextureSlotBits.release(index - m_TextureSlotBase);
}

// 0x710024f6e0
void Texture::finalize(bool withTargets) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    if (m_HasImageSlots) {
        for (s32 i = 0; i < m_ViewCount; i++) {
            m_Manager->unregisterImage(m_ImageSlots[i]);
        }
    }
    for (s32 i = 0; i < m_ViewCount; i++) {
        m_Manager->unregisterTextureView(&m_Views[i]);
        m_Views[i].Finalize(device);
        if (m_ArrayViews != nullptr) {
            m_Manager->unregisterTextureView(&m_ArrayViews[i]);
            m_ArrayViews[i].Finalize(device);
        }
    }
    m_Texture->Finalize(device);
    m_ImageSlots.clear();
    m_ViewSlots.clear();
    m_ArrayViewSlots.clear();
    m_Views.reset();
    m_ArrayViews.reset();
    m_Texture.reset();
    if (withTargets) {
        m_Info.reset();
    }
}

Texture::~Texture() {}

}  // namespace gfx
