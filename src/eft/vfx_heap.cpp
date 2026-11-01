#include "eft/vfx_heap.h"

#include "mem/manager.h"

namespace eft {

VfxHeap::~VfxHeap() {}

void* VfxHeap::Alloc(size_t size, size_t alignment) {
    return mem::g_Manager->Alloc(size, alignment, 0);
}

void VfxHeap::Free(void* ptr) { operator delete(ptr); }

}  // namespace eft
