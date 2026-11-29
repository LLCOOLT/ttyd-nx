#include "fs/memory.h"

#include "mem/manager.h"

namespace fs {

Memory::~Memory() {}

// 0x71009384d8
void* Memory::do_allocate(size_t bytes, size_t alignment) { return mem::g_Manager->Alloc(bytes, alignment, 1); }

// 0x71009384ec
void Memory::do_deallocate(void* p, size_t, size_t) {
    if (p != nullptr) {
        mem::g_Manager->GetAllocator(1)->Free(p);
    }
}

// 0x7100938518
bool Memory::do_is_equal(const nn::MemoryResource&) const { return false; }

}  // namespace fs
