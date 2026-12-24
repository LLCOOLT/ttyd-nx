#pragma once

// nn::gfx command buffers from the NintendoSDK (NVN build, linked into the game). Only what the game
// calls is declared; the classes' real layouts are not mapped beyond their size.

#include <stddef.h>

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNcommandBuffer;
struct NVNmemoryPool;

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;
template <class TTarget>
class TBlendState;
template <class TTarget>
class TDepthStencilState;
template <class TTarget>
class TRasterizerState;
template <class TTarget>
class TVertexState;
template <class TTarget>
class TTexture;
template <class TTarget>
class TBuffer;
template <class TTarget>
class TDepthStencilView;
template <class TTarget>
class TColorTargetView;
template <class TTarget>
class TDescriptorPool;

struct OutOfMemoryEventArg;
template <class TTarget>
class TCommandBuffer;

namespace detail {
template <class TTarget>
class DescriptorPoolImpl;
template <class TTarget>
class VertexStateImpl;
/** The SDK's implementation class under TCommandBuffer: public inline methods forward to it. */
template <class TTarget>
class CommandBufferImpl {
public:
    typedef void (*OutOfMemoryEventCallback)(TCommandBuffer<TTarget>* commandBuffer, const OutOfMemoryEventArg& arg);

    void SetOutOfCommandMemoryEventCallback(OutOfMemoryEventCallback callback);
    void SetOutOfControlMemoryEventCallback(OutOfMemoryEventCallback callback);
    void SetUnorderedAccessBuffer(int slot, ShaderStage stage, const GpuAddress& address, size_t size);
    void SetVertexState(const VertexStateImpl<TTarget>* state);
    void SetVertexBuffer(int bufferIndex, const GpuAddress& address, ptrdiff_t stride, size_t size);
    void Draw(PrimitiveTopology topology, int vertexCount, int vertexOffset);
    void DrawIndexed(PrimitiveTopology topology, IndexFormat indexFormat, const GpuAddress& indexBuffer,
                     int indexCount, int baseVertex);
    void DrawIndexed(PrimitiveTopology topology, IndexFormat indexFormat, const GpuAddress& indexBuffer,
                     int indexCount, int baseVertex, int instanceCount, int baseInstance);
    void FlushMemory(int memoryAccessFlags);
    void InvalidateMemory(int memoryAccessFlags);
    void SetDescriptorPool(const DescriptorPoolImpl<TTarget>* pool);
};
}  // namespace detail
template <class TTarget>
class TViewportScissorState;
template <class TTarget>
class TShader;
class TextureArrayRange;
class TextureCopyRegion;
class TextureSubresource;
class BufferTextureCopyRegion;

enum DepthStencilClearMode {
    DepthStencilClearMode_DepthStencil = 3,
};
enum MemoryPoolProperty {
    MemoryPoolProperty_CpuInvisible = 1 << 0,
    MemoryPoolProperty_CpuUncached = 1 << 1,
    MemoryPoolProperty_CpuCached = 1 << 2,
    MemoryPoolProperty_GpuCached = 1 << 5,
    MemoryPoolProperty_Compressible = 1 << 7,
};

/** How a memory pool is initialized: its properties and the memory it covers. */
class MemoryPoolInfo {
public:
    void SetDefault();
    void SetMemoryPoolProperty(int value) { m_MemoryPoolProperty = value; }
    void SetPoolMemory(void* memory, size_t size) {
        m_pMemory = memory;
        m_PoolMemorySize = static_cast<u32>(size);
    }

private:
    s32 m_MemoryPoolProperty;  // 0x00
    u32 m_PoolMemorySize;      // 0x04
    void* m_pMemory;           // 0x08
    u8 m_Reserved10[0x20 - 0x10];
};
static_assert(sizeof(MemoryPoolInfo) == 0x20, "MemoryPoolInfo layout");

/**
 * A GPU memory pool (0x120 bytes: gfx::GpuMemory's constructor clears the member after it at
 * 0x120).
 */
template <class TTarget>
class TMemoryPool {
public:
    TMemoryPool();
    ~TMemoryPool();
    static size_t GetPoolMemoryAlignment(TDevice<TTarget>* device, const MemoryPoolInfo& info);
    static size_t GetPoolMemorySizeGranularity(TDevice<TTarget>* device, const MemoryPoolInfo& info);
    void Initialize(TDevice<TTarget>* device, const MemoryPoolInfo& info);
    void Finalize(TDevice<TTarget>* device);
    /**
     * The NVN pool behind the object: the first word of the SDK's data (gfx::Manager::draw hands
     * it to the shader scratch memory call).
     */
    ::NVNmemoryPool* GetNvnMemoryPool() const { return *reinterpret_cast<::NVNmemoryPool* const*>(m_Storage); }

private:
    u8 m_Storage[0x120];
};

/** What ran out when a command buffer's out-of-memory callback is called. */
struct OutOfMemoryEventArg {
    size_t minRequiredSize;
};

enum CommandBufferType {
    CommandBufferType_Direct = 0,
    CommandBufferType_Nested = 1,
};

enum QueueCapability {
    QueueCapability_Graphics = 1 << 0,
    QueueCapability_Compute = 1 << 1,
    QueueCapability_Copy = 1 << 2,
};

/** How a command buffer is initialized. */
class CommandBufferInfo {
public:
    void SetDefault();
    void SetCommandBufferType(CommandBufferType value) { m_CommandBufferType = value; }
    void SetQueueCapability(int value) { m_QueueCapability = value; }

private:
    u8 m_CommandBufferType;   // 0x00
    u8 m_Reserved1;
    u16 m_QueueCapability;    // 0x02
    u8 m_Reserved4[0x20 - 0x04];
};
static_assert(sizeof(CommandBufferInfo) == 0x20, "CommandBufferInfo layout");

template <class TTarget>
class TCommandBuffer {
public:
    typedef void (*OutOfMemoryEventCallback)(TCommandBuffer* commandBuffer, const OutOfMemoryEventArg& arg);

    TCommandBuffer();
    ~TCommandBuffer();
    void Finalize(TDevice<TTarget>* device);
    void Initialize(TDevice<TTarget>* device, const CommandBufferInfo& info);
    void SetOutOfCommandMemoryEventCallback(OutOfMemoryEventCallback callback) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetOutOfCommandMemoryEventCallback(callback);
    }
    void SetOutOfControlMemoryEventCallback(OutOfMemoryEventCallback callback) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetOutOfControlMemoryEventCallback(callback);
    }
    /** The SDK's user pointer (ToData()->pUserPtr, at 0xd8). */
    void SetUserPtr(void* value) { *reinterpret_cast<void**>(m_Storage + 0xd8) = value; }
    void* GetUserPtr() const { return *reinterpret_cast<void* const*>(m_Storage + 0xd8); }

    /** The alignment of command memory on `device`. */
    static size_t GetCommandMemoryAlignment(TDevice<TTarget>* device);

    void Reset();
    void AddCommandMemory(TMemoryPool<TTarget>* memoryPool, ptrdiff_t offset, size_t size);
    void AddControlMemory(void* memory, size_t size);
    void Begin();
    void End();

    void SetConstantBuffer(int slot, ShaderStage stage, const GpuAddress& address, size_t size);
    void SetUnorderedAccessBuffer(int slot, ShaderStage stage, const GpuAddress& address, size_t size) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetUnorderedAccessBuffer(slot, stage, address, size);
    }
    /** Binds the texture in `textureSlot` to `slot`, without a sampler (the address is not traced). */
    void SetTexture(int slot, ShaderStage stage, const DescriptorSlot& textureSlot);
    /** Binds the texture and the sampler in `textureSlot` and `samplerSlot` to `slot`. */
    void SetTextureAndSampler(int slot, ShaderStage stage, const DescriptorSlot& textureSlot,
                              const DescriptorSlot& samplerSlot);
    /** Clears the depth and stencil views of `view`. */
    void ClearDepthStencil(TDepthStencilView<TTarget>* view, float depth, int stencil, DepthStencilClearMode clearMode,
                           const TextureArrayRange* arrayRange);
    void SetBlendState(const TBlendState<TTarget>* state);
    void SetDepthStencilState(const TDepthStencilState<TTarget>* state);
    void SetRasterizerState(const TRasterizerState<TTarget>* state);
    void SetVertexState(const TVertexState<TTarget>* state) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetVertexState(
            reinterpret_cast<const detail::VertexStateImpl<TTarget>*>(state));
    }
    /** Binds vertex buffer `bufferIndex` (NVN ignores the stride; only inlined copies exist). */
    void SetVertexBuffer(int bufferIndex, const GpuAddress& address, ptrdiff_t stride, size_t size) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetVertexBuffer(bufferIndex, address, stride, size);
    }
    /** Draws `vertexCount` vertices from `vertexOffset`. */
    void Draw(PrimitiveTopology topology, int vertexCount, int vertexOffset) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->Draw(topology, vertexCount, vertexOffset);
    }
    /** The width of the lines drawn. */
    void SetLineWidth(float width);
    /** Draws `indexCount` indices of `indexBuffer`. */
    void DrawIndexed(PrimitiveTopology topology, IndexFormat indexFormat, const GpuAddress& indexBuffer,
                     int indexCount, int baseVertex) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->DrawIndexed(
            topology, indexFormat, indexBuffer, indexCount, baseVertex);
    }
    void DrawIndexed(PrimitiveTopology topology, IndexFormat indexFormat, const GpuAddress& indexBuffer,
                     int indexCount, int baseVertex, int instanceCount, int baseInstance) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->DrawIndexed(
            topology, indexFormat, indexBuffer, indexCount, baseVertex, instanceCount, baseInstance);
    }
    /** Copies `srcRegion` of `src` into `dstRegion` of `dst`, scaling it. */
    void BlitImage(TTexture<TTarget>* dst, const TextureCopyRegion& dstRegion, const TTexture<TTarget>* src,
                   const TextureCopyRegion& srcRegion, int copyFlags);
    /**
     * Copies `srcRegion` of `src` into `dst` at (`dstU`, `dstV`, `dstW`) of `dstSubresource`
     * (inlined: the NVN copy is called directly; gfx::CaptureFloor::draw).
     */
    void CopyImage(TTexture<TTarget>* dst, const TextureSubresource& dstSubresource, int dstU, int dstV,
                   int dstW, const TTexture<TTarget>* src, const TextureCopyRegion& srcRegion);
    /** Copies a buffer into part of a texture (gfx::GIVolumes::draw). */
    void CopyBufferToImage(TTexture<TTarget>* dst, const TBuffer<TTarget>* src, const BufferTextureCopyRegion& region);
    /** Copies part of a texture into a buffer (gfx::filters::Silhouette::draw). */
    void CopyImageToBuffer(TBuffer<TTarget>* dst, const TTexture<TTarget>* src, const BufferTextureCopyRegion& region);
    /** Clears `view` to a colour. */
    void ClearColor(TColorTargetView<TTarget>* view, float red, float green, float blue, float alpha,
                    const TextureArrayRange* arrayRange);
    /** Draws into `colorTargets` and `depthStencil` from now on. */
    void SetRenderTargets(int colorTargetCount, const TColorTargetView<TTarget>* const* colorTargets,
                          const TDepthStencilView<TTarget>* depthStencil);

    /** Binds the image in `imageSlot` to `slot`. */
    void SetImage(int slot, ShaderStage stage, const DescriptorSlot& imageSlot);
    /** Runs the compute shader on a grid of work groups. */
    void Dispatch(int groupCountX, int groupCountY, int groupCountZ);
    /** Sets the viewports and scissor rectangles of `state`. */
    void SetViewportScissorState(const TViewportScissorState<TTarget>* state);
    /** Runs the commands recorded in `nestedCommandBuffer` from this one. */
    void CallCommandBuffer(const TCommandBuffer<TTarget>* nestedCommandBuffer);
    void FlushMemory(int memoryAccessFlags) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->FlushMemory(memoryAccessFlags);
    }
    void InvalidateMemory(int memoryAccessFlags) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->InvalidateMemory(memoryAccessFlags);
    }
    /** Makes `shader` the shader of the stages in `stageBits` (null unbinds them). */
    void SetShader(const TShader<TTarget>* shader, int stageBits);

    /** The NVN command buffer behind the object (the SDK's ToData()->pNvnCommandBuffer, at 0xb0). */
    ::NVNcommandBuffer* GetNvnCommandBuffer() const {
        return *reinterpret_cast<::NVNcommandBuffer* const*>(m_Storage + 0xb0);
    }
    /**
     * Makes the following commands use the descriptors of `pool` (the texture or the sampler
     * pool); the SDK's inline forward to its implementation class.
     */
    void SetDescriptorPool(const TDescriptorPool<TTarget>* pool) {
        reinterpret_cast<detail::CommandBufferImpl<TTarget>*>(this)->SetDescriptorPool(
            reinterpret_cast<const detail::DescriptorPoolImpl<TTarget>*>(pool));
    }

private:
    u8 m_Storage[0xe0];
};

typedef TCommandBuffer<DefaultApi> CommandBuffer;
typedef TDevice<DefaultApi> Device;
typedef TMemoryPool<DefaultApi> MemoryPool;

}  // namespace gfx
}  // namespace nn
