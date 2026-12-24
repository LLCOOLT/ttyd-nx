// The script system's memory: six size-class pools (as::FastAlloc of 32- to 512-byte blocks) in
// front of the heaps. The script engine allocates through ScriptAlloc and ScriptFree.

#include "as/fast_alloc.h"
#include "as/manager.h"
#include "as/memory.h"
#include "mem/manager.h"
#include "as/context.h"
#include "as/script.h"

namespace as {

// The heap the pools fall back to.
static const s32 POOL_HEAP = 4;

// The pools, one for each size class.
static FastAlloc<Memory32, 0> s_Pool32;
static FastAlloc<Memory64, 0> s_Pool64;
static FastAlloc<Memory128, 0> s_Pool128;
static FastAlloc<Memory256, 0> s_Pool256;
static FastAlloc<Memory384, 0> s_Pool384;
static FastAlloc<Memory512, 0> s_Pool512;
// Set once the pools are set up. Nothing reads it.
static bool s_PoolsReady;
// The blocks handed out by the pools, and by the heap when no pool took the size. Nothing reads them.
static s32 s_PoolAllocCount;
static s32 s_HeapAllocCount;

/** Gives a pool `count` blocks, every one free. */
template <class T>
static void CreatePool(FastAlloc<T, 0>& pool, s32 count) {
    pool.m_List.destroy();
    pool.m_List.m_Buffer = static_cast<T*>(mem::g_Manager->Alloc(count * sizeof(T), 0x10, 0));
    pool.m_List.m_Indices = static_cast<s32*>(mem::g_Manager->Alloc(count * sizeof(s32), 0x10, 0));
    pool.m_List.m_Used = 0;
    pool.m_List.m_Capacity = count;
    for (s32 i = 0; i < count; i++) {
        pool.m_List.m_Indices[i] = i;
    }
    pool.m_Initialized = true;
}

/** Frees the pool's storage. */
template <class T>
static void DestroyPool(FastAlloc<T, 0>& pool) {
    pool.m_List.destroy();
    pool.m_Initialized = false;
}

/** Takes a free block of `pool` into `block`; false when it is full or has no storage. */
// FAKE: always_inline: the original has a copy for each of the six pools, where the compiler would call the last two.
template <class T>
__attribute__((always_inline)) static bool TakeBlock(FastAlloc<T, 0>& pool, void*& block) {
    if (pool.m_List.m_Used == pool.m_List.m_Capacity) {
        return false;
    }
    T* taken = pool.m_List.alloc();
    if (pool.m_List.m_Buffer == nullptr) {
        return false;
    }
    block = taken;
    return true;
}

/** Gives `ptr` back to `pool` if it is one of its blocks. */
// FAKE: always_inline: the original has a copy for each of the six pools, where the compiler would call the last one.
template <class T>
__attribute__((always_inline)) static bool GiveBlock(FastAlloc<T, 0>& pool, void* ptr) {
    u32 index = static_cast<u32>((reinterpret_cast<uintptr_t>(ptr) -
                                  reinterpret_cast<uintptr_t>(pool.m_List.m_Buffer)) /
                                 sizeof(T));
    if (index >= static_cast<u32>(pool.m_List.m_Capacity)) {
        return false;
    }
    nn::os::LockMutex(&pool.m_List.m_Mutex);
    pool.m_List.m_Indices[--pool.m_List.m_Used] = index;
    nn::os::UnlockMutex(&pool.m_List.m_Mutex);
    return true;
}

/** Sets up the size-class pools (as::Manager::initialize). */
void InitializePools() {
    CreatePool(s_Pool32, 0x30000);
    CreatePool(s_Pool64, 0x1c000);
    CreatePool(s_Pool128, 0x24000);
    CreatePool(s_Pool256, 0x3000);
    CreatePool(s_Pool384, 0x1caaa);
    CreatePool(s_Pool512, 0x1800);
    s_PoolsReady = true;
}

/** Frees the pools (as::Manager::finalize). */
void FinalizePools() {
    DestroyPool(s_Pool32);
    DestroyPool(s_Pool64);
    DestroyPool(s_Pool128);
    DestroyPool(s_Pool256);
    DestroyPool(s_Pool384);
    DestroyPool(s_Pool512);
    s_PoolsReady = false;
}

/**
 * A block of the smallest size class that fits `size`; from the heap POOL_HEAP when none fits or the pool is full, and
 * from the default heap while no manager exists.
 */
void* PoolAlloc(size_t size) {
    // Before the manager exists every block comes from the default heap.
    s32 heap = 0;
    if (g_ManagerExists) {
        if (s_Pool32.m_Initialized) {
            s_PoolAllocCount++;
            void* block;
            if (size <= 32) {
                if (TakeBlock(s_Pool32, block)) {
                    return block;
                }
            } else if (size <= 64) {
                if (TakeBlock(s_Pool64, block)) {
                    return block;
                }
            } else if (size <= 128) {
                if (TakeBlock(s_Pool128, block)) {
                    return block;
                }
            } else if (size <= 256) {
                if (TakeBlock(s_Pool256, block)) {
                    return block;
                }
            } else if (size <= 384) {
                if (TakeBlock(s_Pool384, block)) {
                    return block;
                }
            } else if (size <= 512) {
                if (TakeBlock(s_Pool512, block)) {
                    return block;
                }
            }
        }
        s_HeapAllocCount++;
        heap = POOL_HEAP;
    }
    return mem::g_Manager->Alloc(size, 0x10, heap);
}

/** Gives a block of PoolAlloc back to the pool or the heap it came from. */
void PoolFree(void* ptr) {
    if (!g_ManagerExists) {
        mem::g_Manager->Free(ptr);
        return;
    }
    if (s_Pool32.m_Initialized) {
        s_PoolAllocCount--;
        if (GiveBlock(s_Pool32, ptr) || GiveBlock(s_Pool64, ptr) || GiveBlock(s_Pool128, ptr) ||
            GiveBlock(s_Pool256, ptr) || GiveBlock(s_Pool384, ptr) || GiveBlock(s_Pool512, ptr)) {
            return;
        }
    }
    s_HeapAllocCount--;
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(POOL_HEAP)->Free(ptr);
    }
}

/** PoolAlloc as the script engine's allocation function. */
void* ScriptAlloc(size_t size) {
    return PoolAlloc(size);
}

/** PoolFree as the script engine's release function. */
void ScriptFree(void* ptr) {
    PoolFree(ptr);
}

/** A block of the default heap, aligned to 16 bytes. */
void* Alloc(size_t size) {
    return mem::g_Manager->Alloc(size, 0x10, 0);
}

/** Frees a block of Alloc. */
void Free(void* ptr) {
    mem::g_Manager->Free(ptr);
}

}  // namespace as
