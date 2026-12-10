#pragma once

// Set-up functions of the NintendoSDK's movie library (imports): the allocator the library
// allocates with and the cores its threads may run on.

#include <stddef.h>
#include <stdint.h>

namespace movie {

void SetAllocator(void* (*allocate)(size_t size, size_t alignment, void* userData),
                  void (*free)(void* p, void* userData),
                  void* (*reallocate)(void* p, size_t size, void* userData), void* userData);
void SetCoreMask(uint64_t coreMask);

}  // namespace movie
