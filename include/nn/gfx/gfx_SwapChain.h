#pragma once

// nn::gfx fences, semaphores and the swap chain from the NintendoSDK (NVN build, statically linked
// into main). Only what gfx::Manager::draw and main use is here; the sizes are the strides of the
// manager's arrays of them.

#include "nn/gfx/gfx_Variation.h"
#include "nn/os/os_Tick.h"
#include "types.h"

struct NVNwindow;

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;
template <class TTarget>
class TMemoryPool;
template <class TTarget>
class TTexture;
template <class TTarget>
class TColorTargetView;
class SwapChainInfo;
class FenceInfo;
class SemaphoreInfo;

enum SyncResult {
    SyncResult_Success = 0,
    SyncResult_TimeoutExpired = 1,
};

enum AcquireScanBufferResult {
    AcquireScanBufferResult_Success = 0,
    AcquireScanBufferResult_Failed = 1,
};

// A fence the GPU signals once it has run what came before it (an NVNsync at 0x08).
template <class TTarget>
class TFence {
public:
    // Clears the storage (0x7100206bdc; one body with nn::gfx::detail::GlslcDll's constructor).
    TFence();
    // Waits up to `timeout` for the fence (0x7100206c38).
    SyncResult Sync(TimeSpan timeout) const;
    void Initialize(TDevice<TTarget>* device, const FenceInfo& info);  // 0x7100206bf8

private:
    u8 m_Storage[0x58];
};

// A semaphore the swap chain signals once a scan buffer can be drawn into (an NVNsync at 0x08).
template <class TTarget>
class TSemaphore {
public:
    TSemaphore();  // 0x7100206c74 (clears the storage)
    void Initialize(TDevice<TTarget>* device, const SemaphoreInfo& info);  // 0x7100206c90

private:
    u8 m_Storage[0x58];
};

// The display's scan buffers.
template <class TTarget>
class TSwapChain {
public:
    TSwapChain();  // 0x7100206764 (clears the storage)
    // The scan buffer to draw into next; `semaphore` and `fence` are signalled once it is free
    // (0x7100206b68).
    AcquireScanBufferResult AcquireNextScanBufferIndex(int* outScanBufferIndex, TSemaphore<TTarget>* semaphore,
                                                       TFence<TTarget>* fence);
    // The NVN window behind the swap chain (the SDK's ToData()->pNvnWindow, at 0x08).
    // The memory and the alignment the scan buffers of `info` need in a memory pool (0x71002066e4,
    // 0x710020669c).
    static size_t CalculateScanBufferSize(TDevice<TTarget>* device, const SwapChainInfo& info);
    static size_t CalculateScanBufferAlignment(TDevice<TTarget>* device, const SwapChainInfo& info);
    // Makes the swap chain over the layer in `info` (0x7100206780).
    void Initialize(TDevice<TTarget>* device, const SwapChainInfo& info, TMemoryPool<TTarget>* memoryPool,
                    ptrdiff_t memoryPoolOffset, size_t memoryPoolSize);
    // The scan buffers (0x7100206ad0) and their colour target views (0x7100206a38).
    void GetScanBuffers(TTexture<TTarget>** outScanBuffers, int count);
    void GetScanBufferViews(TColorTargetView<TTarget>** outViews, int count);
    ::NVNwindow* GetNvnWindow() const { return *reinterpret_cast<::NVNwindow* const*>(m_Storage + 0x08); }

private:
    // Acquire writes the scan buffer index at 0x194, so the object is at least 0x198 bytes.
    u8 m_Storage[0x198];
};

typedef TFence<DefaultApi> Fence;
typedef TSemaphore<DefaultApi> Semaphore;
typedef TSwapChain<DefaultApi> SwapChain;

}  // namespace gfx
}  // namespace nn
