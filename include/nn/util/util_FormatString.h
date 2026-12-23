#pragma once

// nn::util's printf-style formatting. The game imports only SNPrintf (from nnSdk).

#include <cstddef>

namespace nn {
namespace util {

/**
 * Formats into `buffer` (at most `bufferLength` bytes with the terminator); returns the length the
 * whole output would have.
 */
int SNPrintf(char* buffer, size_t bufferLength, const char* format, ...);

}  // namespace util
}  // namespace nn
