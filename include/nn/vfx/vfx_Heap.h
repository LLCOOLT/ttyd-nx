#pragma once

// nn::vfx::Heap from NintendoWare's effect runtime (statically linked into main). The runtime
// allocates its work memory through this interface; the game passes an eft::VfxHeap. The
// destructor is inline in the SDK, so each user compiles its own copy.

#include <stddef.h>

namespace nn {
namespace vfx {

class Heap {
public:
    virtual ~Heap() {}
    virtual void* Alloc(size_t size, size_t alignment) = 0;
    virtual void Free(void* ptr) = 0;
};

}  // namespace vfx
}  // namespace nn
