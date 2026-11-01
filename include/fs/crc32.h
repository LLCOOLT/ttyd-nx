#pragma once

// The CRC-32 (polynomial 0x04c11db7, with the ARMv8 crc32 instructions) that the file system
// hashes names with: 0x7100000860, library code near the start of .text. Its real name is not
// known; it is called like zlib's crc32 but takes a 64-bit length and returns 32 bits.

#include <stddef.h>

#include "types.h"

extern "C" u32 crc32(u32 crc, const void* data, size_t size);
