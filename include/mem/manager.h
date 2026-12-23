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
    // Initialises the root allocator over the whole address space and carves the sub-heaps with
    // a size (s_HeapInfos) out of it (0x71003134a8); nninitStartup calls it.
    void Initialize();
    // Finalises the sub-heaps that have a buffer, then the root (0x7100313598).
    void Finalize();

    // Allocates from heap `heap`; the first failed allocation is recorded (0x7100313618).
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
    // The record of the first failed allocation: the heap's name, the size of its buffer (or the
    // memory left, for the root), and its free and allocatable sizes at the time.
    bool m_HasFailed;  // 0x260
    const char* m_FailedHeapName;
    size_t m_FailedHeapSize;
    size_t m_FailedFreeSize;
    size_t m_FailedAllocatableSize;
};
static_assert(sizeof(Manager) == 0x288, "Manager layout");

// A sub-heap: its name, a kind (1 for "File" only) and its size; 0 leaves the heap without a
// buffer, so it allocates from the root (0x7100ec0320).
struct HeapInfo {
    const char* name;
    s32 kind;
    size_t size;
};

// The manager in use (0x71025250a8).
extern Manager* g_Manager;

}  // namespace mem
