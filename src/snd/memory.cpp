#include "snd/target_file.h"

#include "mem/manager.h"

namespace snd {

// The heap the sound files' data comes from.
static const s32 FILE_HEAP = 1;

// Gives the sound library memory from the game's file heap.
// 0x71003c0b80
void* Memory::do_allocate(size_t bytes, size_t alignment) {
    return mem::g_Manager->Alloc(bytes, alignment, FILE_HEAP);
}

// Takes such memory back.
// 0x71003c0b94
void Memory::do_deallocate(void* p, size_t bytes, size_t alignment) {
    if (p != nullptr) {
        mem::g_Manager->GetAllocator(FILE_HEAP)->Free(p);
    }
}

// Two memory sources are the same only if they are one object.
// 0x71003c0bc0
bool Memory::do_is_equal(const nn::MemoryResource& other) const { return this == &other; }

}  // namespace snd
