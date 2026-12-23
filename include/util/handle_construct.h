#pragma once

#include "types.h"

namespace util {

/** Constructs a HandlePtr of the table `type` in `storage` (util/handle.cpp). */
void ConstructHandlePtr(void* storage, u32 type);

}  // namespace util
