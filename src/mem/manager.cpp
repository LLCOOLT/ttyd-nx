// mem::Manager: setting the heaps up and tearing them down, and allocation.

#include "mem/manager.h"

namespace mem {

namespace {

// The root allocator's range: the whole of the address space the process may use.
const size_t ROOT_SIZE = 0xf80000000;
// The alignment of a sub-heap's buffer.
const size_t HEAP_ALIGNMENT = 0x400000;

const HeapInfo s_HeapInfos[HEAP_COUNT] = {
    {"Base", 0, 0},
    {"File", 1, 0},
    {"Sound", 0, 0x10000000},
    {"Gfx", 0, 0},
    {"Script", 0, 0x1000000},
    {"Debug", 0, 0x100000},
};

}  // namespace

/**
 * Initialises the root allocator over the whole address space and carves the sub-heaps with a size
 * (s_HeapInfos) out of it; nninitStartup calls it.
 */
void Manager::Initialize() {
    nn::os::MemoryInfo info;
    nn::os::QueryMemoryInfo(&info);
    m_MemoryInfo = info;
    m_Root.Initialize(nullptr, ROOT_SIZE, false);
    for (s32 i = 0; i < HEAP_COUNT; i++) {
        size_t size = s_HeapInfos[i].size;
        if (size == 0) {
            continue;
        }
        void* buffer = m_Root.Allocate(size, HEAP_ALIGNMENT);
        m_Heaps[i].allocator.Initialize(buffer, size, false);
        m_Heaps[i].buffer = buffer;
    }
}

/** Finalises the sub-heaps that have a buffer, then the root. */
void Manager::Finalize() {
    for (s32 i = 0; i < HEAP_COUNT; i++) {
        if (m_Heaps[i].buffer != nullptr) {
            m_Heaps[i].allocator.CleanUpManagementArea();
        }
    }
    m_Root.CleanUpManagementArea();
}

/** Allocates from heap `heap`; the first failed allocation is recorded. */
void* Manager::Alloc(size_t size, size_t alignment, s32 heap) {
    u32 idx = static_cast<u32>(heap);
    nn::mem::StandardAllocator* alloc =
        m_Heaps[idx].buffer != nullptr ? &m_Heaps[idx].allocator : &m_Root;
    void* ptr = alloc->Allocate(size, alignment);
    if (ptr == nullptr && size != 0 && !m_HasFailed) {
        m_HasFailed = true;
        m_FailedHeapName = s_HeapInfos[idx].name;
        // The record reads the heaps through g_Manager.
        Manager* manager = g_Manager;
        void* buffer = manager->m_Heaps[idx].buffer;
        if (buffer != nullptr) {
            m_FailedHeapSize = manager->m_Root.GetSizeOf(buffer);
        } else {
            m_FailedHeapSize =
                manager->m_MemoryInfo.totalAvailableMemorySize - manager->m_MemoryInfo.totalUsedMemorySize;
        }
        Manager* cur = g_Manager;
        m_FailedFreeSize = (cur->m_Heaps[idx].buffer != nullptr ? &cur->m_Heaps[idx].allocator : &cur->m_Root)->GetTotalFreeSize();
        cur = g_Manager;
        m_FailedAllocatableSize = (cur->m_Heaps[idx].buffer != nullptr ? &cur->m_Heaps[idx].allocator : &cur->m_Root)->GetAllocatableSize();
    }
    return ptr;
}

}  // namespace mem
