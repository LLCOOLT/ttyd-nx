#include "fs/memory.h"

#include "mem/manager.h"

namespace fs {

Memory::~Memory() {}

void* Memory::do_allocate(size_t bytes, size_t alignment) { return mem::g_Manager->Alloc(bytes, alignment, 1); }

/** Gives the memory back to the file heap. */
void Memory::do_deallocate(void* p, size_t, size_t) {
    if (p != nullptr) {
        mem::g_Manager->GetAllocator(1)->Free(p);
    }
}

bool Memory::do_is_equal(const nn::MemoryResource&) const { return false; }

}  // namespace fs
