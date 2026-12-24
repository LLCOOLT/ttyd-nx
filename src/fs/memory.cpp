// fs::Memory: the heap that file data comes from (heap 1 of mem::Manager).

#include "fs/memory.h"

#include "mem/manager.h"

namespace fs {

/** Takes memory from the file heap. */
void* Memory::do_allocate(size_t bytes, size_t alignment) {
    return mem::g_Manager->Alloc(bytes, alignment, 1);
}

/** Gives the memory back to the file heap. */
void Memory::do_deallocate(void* p, size_t, size_t) {
    if (p != nullptr) {
        mem::g_Manager->GetAllocator(1)->Free(p);
    }
}

/** Two memories never count as the same. */
bool Memory::do_is_equal(const nn::MemoryResource&) const {
    return false;
}

}  // namespace fs
