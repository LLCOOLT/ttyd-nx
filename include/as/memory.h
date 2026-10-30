#pragma once

#include <stddef.h>

namespace as {

// General-purpose allocation for the script system: the default heap, 16-byte aligned.
// Defined with as::FastAlloc and as::File; not decompiled yet.
void* Alloc(size_t size);
void Free(void* ptr);

} // namespace as
