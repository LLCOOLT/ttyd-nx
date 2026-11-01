#pragma once

// Mounting and the file system's own memory, from the NintendoSDK's nn::fs (imports).

#include <stddef.h>

#include "nn/nn_Result.h"

namespace nn {
namespace fs {

typedef void* (*AllocateFunction)(size_t size);
typedef void (*DeallocateFunction)(void* address, size_t size);

void SetAllocator(AllocateFunction allocate, DeallocateFunction deallocate);

Result QueryMountRomCacheSize(size_t* size);
Result MountRom(const char* name, void* cache, size_t cacheSize);
size_t GetRamDiskBufferSize(size_t size);
Result MountRamDisk(const char* name, void* buffer, size_t bufferSize);
void Unmount(const char* name);
void EnableGlobalFileDataCache(void* buffer, size_t size);

}  // namespace fs
}  // namespace nn
