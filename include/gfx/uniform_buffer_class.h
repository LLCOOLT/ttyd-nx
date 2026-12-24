#pragma once

// gfx::UniformBuffer itself (gfx/uniform_buffer.h has the rest), apart so that gfx/manager.h can hold one:
// gfx::Renderer's own constants.

#include <cstring>
#include <functional>

#include "nn/gfx/gfx_State.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
class MemoryPoolSet;
struct GpuMemory;

/** The two buffers, the one in use and the function that fills them. */
class UniformBufferBase {
public:
    static const s32 BUFFER_COUNT = 2;

    /** Lets `setup` write both buffers. */
    template <class T>
    void fill(const std::function<void(T*)>& setup) {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            setup(static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map()));
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    /** One of the two buffers. */
    struct Slot {
        nn::gfx::Buffer m_Buffer;
    };

    s32 m_Current = 0;                        // 0x00: the buffer the CPU writes this frame
    size_t m_Size = 0;                        // 0x08: of each buffer
    Slot m_Buffers[BUFFER_COUNT];             // 0x10
};
static_assert(sizeof(UniformBufferBase) == 0xa0, "UniformBufferBase layout");
static_assert(offsetof(UniformBufferBase, m_Buffers) == 0x10, "UniformBufferBase layout");

/** A constant buffer kept twice, so that one is written while the GPU reads the other. */
class UniformBuffer : public UniformBufferBase {
public:
    /** Finalizes the buffers that were initialized. */
    void finalize();

    /** Gives both buffers `size` bytes of `memory`, as constant buffers. */
    void initialize(GpuMemory* memory, size_t size);
    /** Makes the buffers with `size` bytes of `memory` each, for the GPU accesses `gpuAccessFlags`. */
    void initialize(GpuMemory* memory, size_t size, s32 gpuAccessFlags);
    /**
     * Gives both buffers `size` bytes of the pools of `pools`, as constant buffers (the models' components
     * take theirs from the model's pools).
     */
    void initialize(MemoryPoolSet* pools, size_t size);
    /**
     * Makes the buffers with `size` bytes of the pools of `pools` each, for the GPU accesses `gpuAccessFlags`
     * (the shapes' sample-count buffers ask for writing and queries).
     */
    void initialize(MemoryPoolSet* pools, size_t size, s32 gpuAccessFlags);

    /** Fills both buffers with a default T. */
    template <class T>
    void clear() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            *static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map()) = T();
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    /** Fills both buffers with zeros. */
    void zero() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            std::memset(m_Buffers[m_Current].m_Buffer.Map(), 0, m_Size);
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    /** Switches to the other buffer and maps it for writing. */
    template <class T>
    T* map() {
        m_Current ^= 1;
        return static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map());
    }

    /** Flushes and unmaps the buffer map() returned. */
    void unmap() {
        size_t size = m_Size;
        nn::gfx::Buffer& buffer = m_Buffers[m_Current].m_Buffer;
        buffer.FlushMappedRange(0, size);
        buffer.Unmap();
    }

    /** The GPU address of the buffer written last. */
    void getGpuAddress(nn::gfx::GpuAddress* address) const { m_Buffers[m_Current].m_Buffer.GetGpuAddress(address); }

    /**
     * Binds the buffer written last as constant buffer `slot` of the vertex and pixel stages, `size` bytes.
     */
    void bindVertexPixel(CommandBuffer& buffer, s32 slot, size_t size) const;

    /** The GPU address of the buffer written last. */
    nn::gfx::GpuAddress gpuAddress() const;
};

}  // namespace gfx
