// gfx::UniformBuffer: a double-buffered nn::gfx buffer.

#include "gfx/uniform_buffer.h"

#include "fake.h"
#include "gfx/memory_pool_set.h"

namespace gfx {

/** Finalizes the buffers that were initialized. */
void UniformBuffer::finalize() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (Slot& slot : m_Buffers) {
        if (slot.m_Buffer.IsInitialized()) {
            slot.m_Buffer.Finalize(device);
        }
    }
}

/** Makes the buffers with `size` bytes of `memory` each, for the GPU accesses `gpuAccessFlags`. */
void UniformBuffer::initialize(GpuMemory* memory, size_t size, s32 gpuAccessFlags) {
    m_Size = size;
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(gpuAccessFlags);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        size_t blockSize = info.GetSize();
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
        ptrdiff_t offset = memory->allocate(alignment, blockSize);
        m_Buffers[i].m_Buffer.Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
    }
}

/** Gives both buffers `size` bytes of `memory`, as constant buffers. */
void UniformBuffer::initialize(GpuMemory* memory, size_t size) {
    m_Size = size;
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        size_t blockSize = info.GetSize();
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
        ptrdiff_t offset = memory->allocate(alignment, blockSize);
        m_Buffers[i].m_Buffer.Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
    }
}

/** Gives both buffers `size` bytes of the pools of `pools`, for the GPU accesses `gpuAccessFlags`. */
void UniformBuffer::initialize(MemoryPoolSet* pools, size_t size, s32 gpuAccessFlags) {
    m_Size = size;
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(gpuAccessFlags);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        size_t blockSize = info.GetSize();
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
        // FAKE: FAKE_VALUE has no effect on what the code does; it settles where the compiler keeps `pools`.
        FAKE_VALUE(pools);
        MemoryPoolSet::Allocation block = pools->allocate(blockSize, alignment);
        m_Buffers[i].m_Buffer.Initialize(device, info, block.m_Pool, block.m_Offset, info.GetSize());
    }
}

/**
 * Gives both buffers `size` bytes of the pools of `pools`, as constant buffers (the models' components take
 * theirs from the model's pools).
 */
void UniformBuffer::initialize(MemoryPoolSet* pools, size_t size) {
    // FAKE: FAKE_VALUE has no effect on what the code does; it settles where the compiler keeps `pools`.
    FAKE_VALUE(pools);
    m_Size = size;
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        size_t blockSize = info.GetSize();
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
        MemoryPoolSet::Allocation block = pools->allocate(blockSize, alignment);
        m_Buffers[i].m_Buffer.Initialize(device, info, block.m_Pool, block.m_Offset, info.GetSize());
    }
}

/** Binds the buffer written last as constant buffer `slot` of the vertex and pixel stages, `size` bytes. */
void UniformBuffer::bindVertexPixel(CommandBuffer& buffer, s32 slot, size_t size) const {
    s32 current = buffer.m_Current;
    const nn::gfx::Buffer& written = m_Buffers[m_Current].m_Buffer;
    nn::gfx::GpuAddress address;
    written.GetGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Vertex, address, size);
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Pixel, address, size);
}

/** The GPU address of the buffer written last. */
nn::gfx::GpuAddress UniformBuffer::gpuAddress() const {
    nn::gfx::GpuAddress address;
    m_Buffers[m_Current].m_Buffer.GetGpuAddress(&address);
    return address;
}

namespace util {

/** Replaces `arg` with a render target's description, as the caller's setup leaves it. */
inline void SetTargetArg(TextureInitArg* arg, s32 width, s32 height, nn::gfx::ImageFormat format,
                         const std::function<void(TextureInitArg&)>& setup) {
    TextureInitArg target;
    target.m_Width = width;
    target.m_Height = height;
    target.m_Depth = 1;
    target.m_ArrayLength = 1;
    target.m_Format = format;
    target.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
    target.m_MultisampleCount = 1;
    target.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer;
    target.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
    if (setup) {
        setup(target);
    }
    *arg = target;
}

/**
 * Creates a `width` x `height` color buffer of `format` and its sampler, each description changed by its
 * setup function, and registers both with the manager.
 */
void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                            const std::function<void(TextureInitArg&)>& textureSetup,
                            const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup) {
    Manager* manager = g_Manager;
    m_Texture.reset(new ColorBuffer(manager));
    // A plain texture's description, replaced by the render target's one the setup may change.
    TextureInitArg arg = {width, height, 1, 1, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, 0x20, 2, 2, 1};
    SetTargetArg(&arg, width, height, format, textureSetup);
    ColorBuffer* texture = m_Texture.get();
    if (memory == nullptr) {
        texture->initialize(arg);
    } else {
        texture->initialize(arg, memory);
    }
    texture->createTargets(arg.m_ArrayLength, arg.m_Format);
    m_TextureSlot = m_Texture->getSlot();
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    if (samplerSetup) {
        samplerSetup(info);
    }
    m_Sampler.Initialize(&manager->m_Device, info);
    m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    m_Width = width;
    m_Height = height;
}

/** Creates the color buffer with the usual texture description; `samplerSetup` may change its sampler's. */
void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                            const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup) {
    initialize(width, height, format, memory, std::function<void(TextureInitArg&)>(), samplerSetup);
}

/** Makes a texture of this size and format with the default sampler settings. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format,
                                                           GpuMemory* memory) {
    initialize(width, height, format, memory, std::function<void(nn::gfx::SamplerInfo&)>());
}

/** Makes the texture the only render target, and with `setsViewport` the viewport and scissor its size. */
void TextureSet::setRenderTarget(CommandBuffer& buffer, bool setViewport) {
    const nn::gfx::ColorTargetView* view = &m_Texture->m_Targets[0];
    buffer.current().SetRenderTargets(1, &view, nullptr);
    if (setViewport) {
        f32 width = m_Width;
        f32 height = m_Height;
        g_Manager->setViewport(buffer, width, height);
    }
}

/** Binds the texture and its sampler as texture `slot` of the pixel stage. */
void TextureSet::bind(CommandBuffer& buffer, s32 slot) const {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& texture = m_TextureSlot;
    const nn::gfx::DescriptorSlot& sampler = m_SamplerSlot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

/** Recreates the texture at a new size (for the filters' screen size events). */
void TextureSet::resize(s32 width, s32 height) {
    m_Texture->resize(width, height);
    m_TextureSlot = m_Texture->getSlot();
    m_Width = width;
    m_Height = height;
}

}  // namespace util

}  // namespace gfx
