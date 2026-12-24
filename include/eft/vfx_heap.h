#pragma once

// The heap the game gives the effect runtime: every allocation goes to the memory manager's
// root heap. The class name comes from the RTTI.

#include <stddef.h>

#include "nn/vfx/vfx_Heap.h"

namespace eft {

/** The memory of the vfx library. */
class VfxHeap : public nn::vfx::Heap {
public:
    ~VfxHeap() override;
    void* Alloc(size_t size, size_t alignment) override;
    void Free(void* ptr) override;
};

}  // namespace eft
