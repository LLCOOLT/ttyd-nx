#pragma once

// nn::gfx::TQueue, NVN build: the queue command buffers are submitted to (gfx::Manager owns the
// game's one). Only what game code uses is here.

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TCommandBuffer;
template <class TTarget>
class TFence;
template <class TTarget>
class TSemaphore;
template <class TTarget>
class TSwapChain;

template <class TTarget>
class TQueue {
public:
    TQueue();  // clears the storage

    /** The SDK's data (NVN build): the device, the NVN queue (0x2000 bytes at 0x10) and its state. */
    struct Data {
        void* pDevice;         // 0x00
        void* pNvnQueue;       // 0x08: points at nvnQueue
        u8 nvnQueue[0x2000];   // 0x10
        u8 state;              // 0x2010: 1 once initialized
        u8 flags;              // 0x2011: bit 0 is cleared when the queue is made
        u8 reserved[0x2028 - 0x2012];
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }

    /**
     * Submits the commands of `commandBuffer`; `fence`, when given, is signalled once the GPU has
     * run them.
     */
    void ExecuteCommand(TCommandBuffer<TTarget>* commandBuffer, TFence<TTarget>* fence);
    /** Waits until the GPU has run everything submitted. */
    void Sync() const;
    /** Makes the GPU wait for `semaphore` before what is submitted next. */
    void SyncSemaphore(const TSemaphore<TTarget>* semaphore);
    /** Sends what was submitted to the GPU. */
    void Flush() const;
    /** Shows the scan buffer last acquired from `swapChain` for `presentInterval` vertical syncs. */
    void Present(TSwapChain<TTarget>* swapChain, int presentInterval);

private:
    u8 m_Storage[0x2028];
};

typedef TQueue<DefaultApi> Queue;

}  // namespace gfx
}  // namespace nn
