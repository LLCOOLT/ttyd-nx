#pragma once

// The nv graphics service of the NintendoSDK (imported by main): the allocator NVN takes its
// memory from and the memory it starts with.

#include "types.h"

namespace nv {

typedef void* (*AllocateFunction)(size_t size, size_t alignment, void* userPtr);
typedef void (*FreeFunction)(void* address, void* userPtr);
typedef void* (*ReallocateFunction)(void* address, size_t size, void* userPtr);

void SetGraphicsAllocator(AllocateFunction allocate, FreeFunction free, ReallocateFunction reallocate, void* userPtr);
void InitializeGraphics(void* memory, size_t size);

}  // namespace nv
