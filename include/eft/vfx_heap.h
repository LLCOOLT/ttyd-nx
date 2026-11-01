#pragma once

// The heap the game gives the effect runtime: every allocation goes to the memory manager's
// root heap. The class name comes from the RTTI.

#include <stddef.h>

#include "nn/vfx/vfx_Heap.h"

namespace eft {

class VfxHeap : public nn::vfx::Heap {
public:
    ~VfxHeap() override;                                  // 0x710022de84
    void* Alloc(size_t size, size_t alignment) override;  // 0x710022de44
    void Free(void* ptr) override;                        // 0x710022de58
};

}  // namespace eft
