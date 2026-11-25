#pragma once

#include <stddef.h>

namespace as {

// General-purpose allocation for the script system: the default heap, 16-byte aligned.
// Defined with as::FastAlloc and as::File; not decompiled yet.
void* Alloc(size_t size);
void Free(void* ptr);

// Frees a block of the script system's size-class pools, or of the heap it came from when it
// is in no pool (0x71003be2b0). Not decompiled yet.
void PoolFree(void* ptr);

} // namespace as
