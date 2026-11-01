#pragma once

#include "types.h"

namespace snd {
namespace fnd {

// The CRC-32 (IEEE 802.3, reflected) of a string: of its first `length` characters, or of the
// whole string when `length` is 0 (0x7100025150). A null string hashes to 0.
u32 CalcCrc32(const char* str, u32 length);

}  // namespace fnd
}  // namespace snd
