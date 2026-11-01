#pragma once

// nn::os::MemoryInfo from the NintendoSDK, filled by nn::os::QueryMemoryInfo (an import).

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace os {

struct MemoryInfo {
    int64_t totalAvailableMemorySize;
    size_t totalUsedMemorySize;
    size_t totalMemoryHeapSize;
    size_t allocatedMemoryHeapSize;
    size_t programSize;
    size_t totalThreadStackSize;
    int threadCount;
};

void QueryMemoryInfo(MemoryInfo* info);

}  // namespace os
}  // namespace nn
