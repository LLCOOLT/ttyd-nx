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

class MemoryPoolSet;

class UniformBuffer {
public:
    static const s32 BUFFER_COUNT = 2;

    // Finalizes the buffers that were initialized.
    void finalize();

    // Gives both buffers `size` bytes of `memory`, as constant buffers (only inlined copies exist
    // in main: the render objects' buffers from the manager's memory).
    void initialize(GpuMemory* memory, size_t size);
    // The same with the buffers' GPU access flags (only inlined copies exist in main).
    void initialize(GpuMemory* memory, size_t size, s32 gpuAccessFlags);
    // Gives both buffers `size` bytes of the pools of `pools`, as constant buffers (0x710024fbec;
    // the models' components take theirs from the model's pools).
    void initialize(MemoryPoolSet* pools, size_t size);
    // The same with the buffers' GPU access flags (0x710024fb1c; the shapes' sample-count buffers
    // use 0x802).
    void initialize(MemoryPoolSet* pools, size_t size, s32 gpuAccessFlags);

    // Fills both buffers with a default T.
    template <class T>
    void clear() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            *static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map()) = T();
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    // Fills both buffers with zeros.
    void zero() {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            std::memset(m_Buffers[m_Current].m_Buffer.Map(), 0, m_Size);
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    // Lets `setup` write both buffers.
    template <class T>
    void fill(const std::function<void(T*)>& setup) {
        for (s32 i = 0; i < BUFFER_COUNT; i++) {
            setup(static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map()));
            m_Buffers[m_Current].m_Buffer.Unmap();
            m_Current ^= 1;
        }
    }

    // Switches to the other buffer and maps it for writing.
    template <class T>
    T* map() {
        m_Current ^= 1;
        return static_cast<T*>(m_Buffers[m_Current].m_Buffer.Map());
    }

    // Flushes and unmaps the buffer map() returned.
    void unmap() {
        size_t size = m_Size;
        nn::gfx::Buffer& buffer = m_Buffers[m_Current].m_Buffer;
        buffer.FlushMappedRange(0, size);
        buffer.Unmap();
    }

    // The GPU address of the buffer written last.
    void getGpuAddress(nn::gfx::GpuAddress* address) const { m_Buffers[m_Current].m_Buffer.GetGpuAddress(address); }

    // Binds the buffer written last as constant buffer `slot` of the vertex and pixel stages,
    // `size` bytes (src/gfx/uniform_buffer.cpp; only inlined copies exist in main). Defined in
    // another file so that its address local does not stop the caller's closing tail call.
    void bindVertexPixel(CommandBuffer& buffer, s32 slot, size_t size) const;

    // The same, returned (src/gfx/uniform_buffer.cpp; only inlined copies exist in main).
    nn::gfx::GpuAddress gpuAddress() const;

    // Each buffer sits in a struct of its own. finalize() then reaches a buffer as the first member
    // of its slot, so the inlined finalize's buffer addresses stay apart from the ones the owner's
    // member destructors use (main computes them again after the finalize).
    struct Slot {
        nn::gfx::Buffer m_Buffer;
    };

    s32 m_Current = 0;                        // 0x00: the buffer the CPU writes this frame
    size_t m_Size = 0;                        // 0x08: of each buffer
    Slot m_Buffers[BUFFER_COUNT];             // 0x10
};

namespace util {

// A texture and the sampler it is read with (RTTI gfx::util::TextureSet).
class TextureSet {
public:
    // Creates a `width` x `height` color buffer of `format` and its sampler, each description
    // changed by its setup function, and registers both with the manager (0x7100251a88).
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(TextureInitArg&)>& textureSetup,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    // The same without a texture setup, and without either (src/gfx/uniform_buffer.cpp; only inlined
    // copies exist in main). The empty setups made here are known in this file not to be written by
    // the full initialize, so their destructors fold away before ThinLTO imports these into the
    // callers; an empty setup the caller passes keeps its destructor (main: GlowFilter, ReflectionObj).
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                    const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup);
    void initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory);

    void finalize() {
        if (m_Texture != nullptr) {
            m_Sampler.Finalize(&g_Manager->m_Device);
            m_Texture->finalize();
        }
    }

    // Recreates the texture at a new size (the filters' screen size events; src/gfx/uniform_buffer.cpp,
    // only inlined copies exist in main).
    void resize(s32 width, s32 height);
    // Makes the texture the only render target, and with `setsViewport` the viewport and scissor
    // its size (0x7100251c8c; name invented).
    void setRenderTarget(CommandBuffer& buffer, bool setsViewport);

    // Binds the texture and its sampler as texture `slot` of the pixel stage (src/gfx/uniform_buffer.cpp;
    // only inlined copies exist in main; name invented).
    void bind(CommandBuffer& buffer, s32 slot) const;

    std::unique_ptr<ColorBuffer> m_Texture;        // 0x00
    nn::gfx::Sampler m_Sampler;                    // 0x08
    nn::gfx::DescriptorSlot m_TextureSlot;         // 0x80
    nn::gfx::DescriptorSlot m_SamplerSlot;         // 0x88
    s32 m_Width = 0;                               // 0x90
    s32 m_Height = 0;                              // 0x94
};

}  // namespace util

}  // namespace gfx
