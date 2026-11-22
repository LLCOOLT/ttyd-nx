#pragma once

// The game's memory manager: the heap behind operator new/delete and malloc/free. It splits the
// process's memory into one root allocator and a row of sub-heaps; an empty sub-heap falls back
// to the root. 0x71003134a8 sets it up, 0x7100313598 cleans it up.

#include <stddef.h>

#include "nn/mem/mem_StandardAllocator.h"
#include "nn/os/os_MemoryInfo.h"
#include "types.h"

namespace mem {

const s32 HEAP_COUNT = 6;

class Manager {
public:
    // Allocates from heap `heap` (0x7100313618). Not decompiled yet.
    void* Alloc(size_t size, size_t alignment, s32 heap);

    nn::mem::StandardAllocator* GetAllocator(s32 heap) {
        return m_Heaps[heap].buffer != nullptr ? &m_Heaps[heap].allocator : &m_Root;
    }

    // Frees a block of heap 0; null is ignored. The manager is loaded before the null test, so
    // it is kept across the test (as::FastAlloc's destructors).
    void Free(void* ptr) {
        if (ptr != nullptr) {
            GetAllocator(0)->Free(ptr);
        }
    }

private:
    struct Heap {
        nn::mem::StandardAllocator allocator;
        void* buffer;
    };

    nn::os::MemoryInfo m_MemoryInfo;
    nn::mem::StandardAllocator m_Root;
    Heap m_Heaps[HEAP_COUNT];
    // 0x260 onward: the record of the first failed allocation. Not mapped yet.
};

// The manager in use (0x71025250a8).
extern Manager* g_Manager;

}  // namespace mem
