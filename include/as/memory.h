#pragma once

// The script system's memory functions: the size-class pools in front of the heaps (src/as.cpp).

#include <stddef.h>

#include "types.h"

namespace as {

/**
 * General-purpose allocation for the script system: the default heap, 16-byte aligned.
 */
void* Alloc(size_t size);
void Free(void* ptr);

/**
 * Frees a block of the script system's size-class pools, or of the heap it came from when it is in no
 * pool.
 */
void PoolFree(void* ptr);

/** The size classes of the pools: a block of 32, 64, 128, 256, 384 or 512 bytes. */
template <size_t N>
struct MemoryBlock {
    u8 m_Bytes[N];
};
struct Memory32 : MemoryBlock<32> {};
struct Memory64 : MemoryBlock<64> {};
struct Memory128 : MemoryBlock<128> {};
struct Memory256 : MemoryBlock<256> {};
struct Memory384 : MemoryBlock<384> {};
struct Memory512 : MemoryBlock<512> {};

/** Sets up the size-class pools (as::Manager::initialize) and frees them (as::Manager::finalize). */
void InitializePools();
void FinalizePools();
/**
 * A block of the smallest size class that fits `size`, or of heap 4 when none fits or the pool is full;
 * heap 0 while no manager exists.
 */
void* PoolAlloc(size_t size);
/** PoolAlloc and PoolFree as the script engine's memory functions. */
void* ScriptAlloc(size_t size);
void ScriptFree(void* ptr);

} // namespace as
