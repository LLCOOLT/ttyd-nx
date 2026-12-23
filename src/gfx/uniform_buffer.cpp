// gfx::UniformBuffer.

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

/** The same with the buffers' GPU access flags. */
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

/** The same with the buffers' GPU access flags (the shapes' sample-count buffers use 0x802). */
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
        // FAKE: steers the register of `pools` to the original's; no code.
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
    // FAKE: steers the register of `pools` to the original's; no code.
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

/**
 * Binds the buffer written last as constant buffer `slot` of the vertex and pixel stages, `size` bytes
 * (src/gfx/uniform_buffer.cpp). Defined in another file so that its address local does not stop the caller's
 * closing tail call.
 */
void UniformBuffer::bindVertexPixel(CommandBuffer& buffer, s32 slot, size_t size) const {
    s32 current = buffer.m_Current;
    const nn::gfx::Buffer& written = m_Buffers[m_Current].m_Buffer;
    nn::gfx::GpuAddress address;
    written.GetGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Vertex, address, size);
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Pixel, address, size);
}

/** The same, returned (src/gfx/uniform_buffer.cpp). */
nn::gfx::GpuAddress UniformBuffer::gpuAddress() const {
    nn::gfx::GpuAddress address;
    m_Buffers[m_Current].m_Buffer.GetGpuAddress(&address);
    return address;
}

namespace util {

/** Replaces `arg` with a render target's description, as the caller's setup leaves it. */
inline void SetTargetArg(TextureInitArg* arg, s32 width, s32 height, nn::gfx::ImageFormat format,
                         bool hasSetup, const std::function<void(TextureInitArg&)>& setup) {
    TextureInitArg target;
    target.m_Width = width;
    target.m_Height = height;
    target.m_Depth = 1;
    target.m_ArrayLength = 1;
    target.m_Format = format;
    // FAKE: keep the plain description's sample count store from being eliminated by DSE
    *const_cast<volatile s32*>(&arg->m_MultisampleCount) = 1;
    target.m_TileMode = 2;
    target.m_MultisampleCount = 1;
    target.m_GpuAccessFlags = 0xa0;
    target.m_MemoryIndex = 2;
    if (hasSetup) {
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
    bool hasSetup = static_cast<bool>(textureSetup);
    // FAKE: `fmt` is bound to w26, the register it has in the original.
    register nn::gfx::ImageFormat fmt asm("w26") = format;
    TextureInitArg arg = {width, height, 1, 1, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, 0x20, 2, 2, 1};
    SetTargetArg(&arg, width, height, fmt, hasSetup, textureSetup);
    ColorBuffer* texture = m_Texture.get();
    if (memory == nullptr) {
        texture->initialize(arg);
    } else {
        texture->initialize(arg, memory);
    }
    texture->createTargets(arg.m_ArrayLength, arg.m_Format);
    // FAKE: an empty asm reads `fmt` here, so that it stays live up to this point.
    FAKE_USE_VOLATILE(fmt);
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

/** The same without a texture setup, and without either. */
void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                            const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup) {
    initialize(width, height, format, memory, std::function<void(TextureInitArg&)>(), samplerSetup);
}

// FAKE: always_inline: the original has the empty setups' stack slots of the MovieDrawObj constructor behind
// those of the helpers inlined into it later at the link.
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

/** Binds the texture and its sampler as texture `slot` of the pixel stage (src/gfx/uniform_buffer.cpp). */
void TextureSet::bind(CommandBuffer& buffer, s32 slot) const {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& texture = m_TextureSlot;
    const nn::gfx::DescriptorSlot& sampler = m_SamplerSlot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

/** Recreates the texture at a new size (the filters' screen size events; src/gfx/uniform_buffer.cpp). */
void TextureSet::resize(s32 width, s32 height) {
    m_Texture->resize(width, height);
    m_TextureSlot = m_Texture->getSlot();
    m_Width = width;
    m_Height = height;
}

}  // namespace util

}  // namespace gfx
