// gfx::UniformBuffer.

#include "gfx/uniform_buffer.h"

namespace gfx {

void UniformBuffer::finalize() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (nn::gfx::Buffer& buffer : m_Buffers) {
        if (buffer.IsInitialized()) {
            buffer.Finalize(device);
        }
    }
}

void UniformBuffer::initialize(GpuMemory* memory, size_t size) {
    m_Size = size;
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
        ptrdiff_t offset = memory->allocate(alignment, info.GetSize());
        m_Buffers[i].Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
    }
}

nn::gfx::GpuAddress UniformBuffer::gpuAddress() const {
    nn::gfx::GpuAddress address;
    m_Buffers[m_Current].GetGpuAddress(&address);
    return address;
}

namespace util {

void TextureSet::resize(s32 width, s32 height) {
    m_Texture->resize(width, height);
    m_TextureSlot = m_Texture->getSlot();
    m_Width = width;
    m_Height = height;
}

}  // namespace util

}  // namespace gfx
