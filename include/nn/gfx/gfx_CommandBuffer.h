#pragma once

// nn::gfx command buffers from the NintendoSDK (NVN build, statically linked into main). Only
// what the game calls is declared; the classes' real layouts are not mapped beyond their size.

#include <stddef.h>

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNcommandBuffer;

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
class TTexture;
template <class TTarget>
class TDepthStencilView;
template <class TTarget>
class TColorTargetView;
template <class TTarget>
class TViewportScissorState;
class TextureArrayRange;
class TextureCopyRegion;

enum DepthStencilClearMode {
    DepthStencilClearMode_Depth = 1,
    DepthStencilClearMode_Stencil = 2,
    DepthStencilClearMode_DepthStencil = 3,
};
// A GPU memory pool. Its size is inferred from the member the game keeps after one.
template <class TTarget>
class TMemoryPool {
private:
    u8 m_Storage[0x128];
};

template <class TTarget>
class TCommandBuffer {
public:
    // The alignment of command memory on `device` (0x71001fe218).
    static size_t GetCommandMemoryAlignment(TDevice<TTarget>* device);

    void Reset();  // 0x71001fe41c
    void AddCommandMemory(TMemoryPool<TTarget>* memoryPool, ptrdiff_t offset, size_t size);  // 0x71001fe3e0
    void AddControlMemory(void* memory, size_t size);  // 0x71001fe3f8
    void Begin();  // 0x71001fe420
    void End();    // 0x71001fe47c

    void SetConstantBuffer(int slot, ShaderStage stage, const GpuAddress& address, size_t size);  // 0x71001ff8d4
    void SetUnorderedAccessBuffer(int slot, ShaderStage stage, const GpuAddress& address, size_t size);  // 0x71001ff940
    // Binds the texture and the sampler in `textureSlot` and `samplerSlot` to `slot` (0x71001ff774).
    void SetTextureAndSampler(int slot, ShaderStage stage, const DescriptorSlot& textureSlot,
                              const DescriptorSlot& samplerSlot);
    // Clears the depth and stencil views of `view` (0x71001ff550).
    void ClearDepthStencil(TDepthStencilView<TTarget>* view, float depth, int stencil, DepthStencilClearMode clearMode,
                           const TextureArrayRange* arrayRange);
    void SetBlendState(const TBlendState<TTarget>* state);                // 0x71001fe798
    void SetDepthStencilState(const TDepthStencilState<TTarget>* state);  // 0x71001fe83c
    void SetRasterizerState(const TRasterizerState<TTarget>* state);      // 0x71001fe69c
    // Copies `srcRegion` of `src` into `dstRegion` of `dst`, scaling it (0x71001ff154).
    void BlitImage(TTexture<TTarget>* dst, const TextureCopyRegion& dstRegion, const TTexture<TTarget>* src,
                   const TextureCopyRegion& srcRegion, int copyFlags);
    // Clears `view` to a colour (0x71001ff320).
    void ClearColor(TColorTargetView<TTarget>* view, float red, float green, float blue, float alpha,
                    const TextureArrayRange* arrayRange);
    // Draws into `colorTargets` and `depthStencil` from now on (0x71001fe9c0).
    void SetRenderTargets(int colorTargetCount, const TColorTargetView<TTarget>* const* colorTargets,
                          const TDepthStencilView<TTarget>* depthStencil);

    // Binds the image in `imageSlot` to `slot` (0x71001ff860).
    void SetImage(int slot, ShaderStage stage, const DescriptorSlot& imageSlot);
    // Runs the compute shader on a grid of work groups (0x71001fe4b8).
    void Dispatch(int groupCountX, int groupCountY, int groupCountZ);
    // Sets the viewports and scissor rectangles of `state` (0x71001feabc).
    void SetViewportScissorState(const TViewportScissorState<TTarget>* state);
    // Runs the commands recorded in `nestedCommandBuffer` from this one (0x71001ff6dc).
    void CallCommandBuffer(const TCommandBuffer<TTarget>* nestedCommandBuffer);

    // The NVN command buffer behind the object (the SDK's ToData()->pNvnCommandBuffer, at 0xb0).
    ::NVNcommandBuffer* GetNvnCommandBuffer() const {
        return *reinterpret_cast<::NVNcommandBuffer* const*>(m_Storage + 0xb0);
    }

private:
    u8 m_Storage[0xe0];
};

typedef TCommandBuffer<DefaultApi> CommandBuffer;
typedef TDevice<DefaultApi> Device;
typedef TMemoryPool<DefaultApi> MemoryPool;

}  // namespace gfx
}  // namespace nn
