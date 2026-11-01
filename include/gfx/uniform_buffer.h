#pragma once

// gfx::UniformBuffer (RTTI name, from the Finalizer's lambdas): a double-buffered nn::gfx buffer.
// Member names are invented (NAME_PROVENANCE.md).

#include "gfx/manager.h"
#include "gfx/texture.h"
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
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            if (m_Buffers[i].IsInitialized()) {
                m_Buffers[i].Finalize(device);
            }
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
    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    ColorBuffer* m_Texture;      // 0x00
    nn::gfx::Sampler m_Sampler;  // 0x08
};

}  // namespace util

}  // namespace gfx
