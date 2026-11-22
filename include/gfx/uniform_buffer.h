#pragma once

// gfx::UniformBuffer (RTTI name, from the Finalizer's lambdas): a double-buffered nn::gfx buffer.
// Member names are invented (NAME_PROVENANCE.md).

#include <cstring>
#include <functional>
#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/texture.h"
#include "nn/gfx/gfx_Enum.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class UniformBuffer {
public:
    static const s32 BUFFER_COUNT = 2;

    // Finalizes the buffers that were initialized.
    void finalize() {
        nn::gfx::Device* device = &g_Manager->m_Device;
        for (nn::gfx::Buffer& buffer : m_Buffers) {
            if (buffer.IsInitialized()) {
                buffer.Finalize(device);
            }
        }
    }

    // Gives both buffers `size` bytes of `memory`, as constant buffers.
    void initialize(GpuMemory* memory, size_t size) {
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

    // Fills both buffers with a default T.
    template <class T>
    void clear() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            *static_cast<T*>(m_Buffers[m_Current].Map()) = T();
            m_Buffers[m_Current].Unmap();
            m_Current ^= 1;
        }
    }

    // Fills both buffers with zeros.
    void zero() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            std::memset(m_Buffers[m_Current].Map(), 0, m_Size);
            m_Buffers[m_Current].Unmap();
            m_Current ^= 1;
        }
    }

    // Lets `setup` write both buffers.
    template <class T>
    void fill(const std::function<void(T*)>& setup) {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            setup(static_cast<T*>(m_Buffers[m_Current].Map()));
            m_Buffers[m_Current].Unmap();
            m_Current ^= 1;
        }
    }

    // Switches to the other buffer and maps it for writing.
    template <class T>
    T* map() {
        m_Current ^= 1;
        return static_cast<T*>(m_Buffers[m_Current].Map());
    }

    // Flushes and unmaps the buffer map() returned.
    void unmap() {
        nn::gfx::Buffer& buffer = m_Buffers[m_Current];
        buffer.FlushMappedRange(0, m_Size);
        buffer.Unmap();
    }

    // The GPU address of the buffer written last.
    void getGpuAddress(nn::gfx::GpuAddress* address) const { m_Buffers[m_Current].GetGpuAddress(address); }

    s32 m_Current = 0;                        // 0x00: the buffer the CPU writes this frame
    size_t m_Size = 0;                        // 0x08: of each buffer
    nn::gfx::Buffer m_Buffers[BUFFER_COUNT];  // 0x10
};

namespace util {

// A texture and the sampler it is read with (RTTI gfx::util::TextureSet).
class TextureSet {
public:
    // Creates a `width` x `height` color buffer of `format` and its sampler, each description
    // changed by its setup function, and registers both with the manager (0x7100251a88).
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(TextureInitArg&)>& textureSetup = nullptr,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup = nullptr);

    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    std::unique_ptr<ColorBuffer> m_Texture;        // 0x00
    nn::gfx::Sampler m_Sampler;                    // 0x08
    nn::gfx::DescriptorSlot m_TextureSlot;         // 0x80
    nn::gfx::DescriptorSlot m_SamplerSlot;         // 0x88
    s32 m_Width = 0;                               // 0x90
    s32 m_Height = 0;                              // 0x94
};

}  // namespace util

}  // namespace gfx
