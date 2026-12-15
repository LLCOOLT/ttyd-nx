#pragma once

// nn::gfx descriptor pools from the NintendoSDK (NVN build, statically linked into main).

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNsamplerPool;
struct NVNtexturePool;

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
    TDescriptorPool();  // 0x71001fff3c (clears the storage)
    // The memory and alignment a pool of `info` needs in a memory pool (0x71001ffdcc, 0x71001ffea4).
    static size_t GetDescriptorPoolMemorySize(TDevice<TTarget>* device, const DescriptorPoolInfo& info);
    static size_t GetDescriptorPoolMemoryAlignment(TDevice<TTarget>* device, const DescriptorPoolInfo& info);
    void Initialize(TDevice<TTarget>* device, const DescriptorPoolInfo& info, TMemoryPool<TTarget>* memoryPool,
                    ptrdiff_t memoryPoolOffset, size_t memoryPoolSize);  // 0x71001fff50
    void BeginUpdate();  // 0x7100200074
    void EndUpdate();    // 0x7100200080
    // Writes the descriptor of the view at `index` (0x710020008c), or of the view as an image
    // (0x71002000a8).
    void SetTextureView(s32 index, const TTextureView<TTarget>* view);
    void SetImage(s32 index, const TTextureView<TTarget>* view);
    // The slot of descriptor `index` (0x71002000c4), and the index of `slot` (0x7100200108).
    void GetDescriptorSlot(DescriptorSlot* outSlot, s32 index) const;
    s32 GetDescriptorSlotIndex(const DescriptorSlot& slot) const;

    // The pool's data (the SDK's ToData()); the NVN pool sits at 0x10.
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
