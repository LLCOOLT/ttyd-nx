// gfx::Texture.

#include "gfx/texture.h"

#include <cstring>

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

Texture::~Texture() {}

}  // namespace gfx
