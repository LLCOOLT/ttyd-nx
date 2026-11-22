#pragma once

// nn::os::FlushDataCache from the NintendoSDK (an import).

#include <stddef.h>

namespace nn {
namespace os {

void FlushDataCache(const void* address, size_t size);

}  // namespace os
}  // namespace nn
