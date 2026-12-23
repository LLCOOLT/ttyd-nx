// gfx::UniformBuffer.

#include "gfx/uniform_buffer.h"

#include "fake.h"
#include "gfx/memory_pool_set.h"

namespace gfx {

void UniformBuffer::finalize() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (Slot& slot : m_Buffers) {
        if (slot.m_Buffer.IsInitialized()) {
            slot.m_Buffer.Finalize(device);
        }
    }
}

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

// 0x710024fb1c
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
        // FAKE: steers the register of `pools` to main's; no code.
        FAKE_VALUE(pools);
        MemoryPoolSet::Allocation block = pools->allocate(blockSize, alignment);
        m_Buffers[i].m_Buffer.Initialize(device, info, block.m_Pool, block.m_Offset, info.GetSize());
    }
}

// 0x710024fbec
void UniformBuffer::initialize(MemoryPoolSet* pools, size_t size) {
    // FAKE: steers the register of `pools` to main's; no code.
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

void UniformBuffer::bindVertexPixel(CommandBuffer& buffer, s32 slot, size_t size) const {
    s32 current = buffer.m_Current;
    const nn::gfx::Buffer& written = m_Buffers[m_Current].m_Buffer;
    nn::gfx::GpuAddress address;
    written.GetGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.m_Buffers[current];
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Vertex, address, size);
    commands.SetConstantBuffer(slot, nn::gfx::ShaderStage_Pixel, address, size);
}

nn::gfx::GpuAddress UniformBuffer::gpuAddress() const {
    nn::gfx::GpuAddress address;
    m_Buffers[m_Current].m_Buffer.GetGpuAddress(&address);
    return address;
}

namespace util {

// Replaces `arg` with a render target's description, as the caller's setup leaves it.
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

// 0x7100251a88
void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                            const std::function<void(TextureInitArg&)>& textureSetup,
                            const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup) {
    Manager* manager = g_Manager;
    m_Texture.reset(new ColorBuffer(manager));
    // A plain texture's description, replaced by the render target's one the setup may change.
    bool hasSetup = static_cast<bool>(textureSetup);
    // FAKE: `fmt` is bound to w26, the register it has in main.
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

void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format, GpuMemory* memory,
                            const std::function<void(nn::gfx::SamplerInfo&)>& samplerSetup) {
    initialize(width, height, format, memory, std::function<void(TextureInitArg&)>(), samplerSetup);
}

// FAKE: always_inline: main has the empty setups' stack slots of the MovieDrawObj constructor
// behind those of the helpers inlined into it later at the link.
__attribute__((always_inline)) void TextureSet::initialize(s32 width, s32 height, nn::gfx::ImageFormat format,
                                                           GpuMemory* memory) {
    initialize(width, height, format, memory, std::function<void(nn::gfx::SamplerInfo&)>());
}

// 0x7100251c8c
void TextureSet::setRenderTarget(CommandBuffer& buffer, bool setViewport) {
    const nn::gfx::ColorTargetView* view = &m_Texture->m_Targets[0];
    buffer.current().SetRenderTargets(1, &view, nullptr);
    if (setViewport) {
        f32 width = m_Width;
        f32 height = m_Height;
        g_Manager->setViewport(buffer, width, height);
    }
}

void TextureSet::bind(CommandBuffer& buffer, s32 slot) const {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& texture = m_TextureSlot;
    const nn::gfx::DescriptorSlot& sampler = m_SamplerSlot;
    buffer.m_Buffers[current].SetTextureAndSampler(slot, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

void TextureSet::resize(s32 width, s32 height) {
    m_Texture->resize(width, height);
    m_TextureSlot = m_Texture->getSlot();
    m_Width = width;
    m_Height = height;
}

}  // namespace util

}  // namespace gfx
