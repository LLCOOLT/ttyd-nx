#pragma once

// nn::gfx command buffers from the NintendoSDK (NVN build, statically linked into main). Only
// what the game calls is declared; the classes' real layouts are not mapped beyond their size.

#include <stddef.h>

#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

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
    void SetBlendState(const TBlendState<TTarget>* state);                // 0x71001fe798
    void SetDepthStencilState(const TDepthStencilState<TTarget>* state);  // 0x71001fe83c
    void SetRasterizerState(const TRasterizerState<TTarget>* state);      // 0x71001fe69c

private:
    u8 m_Storage[0xe0];
};

typedef TCommandBuffer<DefaultApi> CommandBuffer;
typedef TDevice<DefaultApi> Device;
typedef TMemoryPool<DefaultApi> MemoryPool;

}  // namespace gfx
}  // namespace nn
