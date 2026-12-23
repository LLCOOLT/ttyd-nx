#pragma once

// nn::gfx descriptor pools from the NintendoSDK (NVN build, linked into the game).

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

class DescriptorPoolInfo;
template <class TTarget>
class TDevice;
template <class TTarget>
class TMemoryPool;

template <class TTarget>
class TDescriptorPool {
public:
    TDescriptorPool();  // clears the storage
    /** The memory and alignment a pool of `info` needs in a memory pool. */
    static size_t GetDescriptorPoolMemorySize(TDevice<TTarget>* device, const DescriptorPoolInfo& info);
    static size_t GetDescriptorPoolMemoryAlignment(TDevice<TTarget>* device, const DescriptorPoolInfo& info);
    void Initialize(TDevice<TTarget>* device, const DescriptorPoolInfo& info, TMemoryPool<TTarget>* memoryPool,
                    ptrdiff_t memoryPoolOffset, size_t memoryPoolSize);
    void BeginUpdate();
    void EndUpdate();
    /** Writes the descriptor of the view at `index`, or of the view as an image. */
    void SetTextureView(s32 index, const TTextureView<TTarget>* view);
    void SetImage(s32 index, const TTextureView<TTarget>* view);
    /** The slot of descriptor `index`, and the index of `slot`. */
    void GetDescriptorSlot(DescriptorSlot* outSlot, s32 index) const;
    s32 GetDescriptorSlotIndex(const DescriptorSlot& slot) const;

    /** The pool's data (the SDK's ToData()); the NVN pool sits at 0x10. */
    struct Data {
        u8 reserved[0x10];
        void* pNvnPool;  // 0x10
        u8 reserved2[0x40 - 0x18];
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }

private:
    u8 m_Storage[0x40];
};

typedef TDescriptorPool<DefaultApi> DescriptorPool;

}  // namespace gfx
}  // namespace nn
