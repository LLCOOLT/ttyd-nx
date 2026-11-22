#pragma once

// nn::util's character encoding conversions from the NintendoSDK (imported).

#include "types.h"

namespace nn {
namespace util {

enum CharacterEncodingResult {
    CharacterEncodingResult_Success = 0,
    CharacterEncodingResult_BadLength = 1,
    CharacterEncodingResult_InvalidFormat = 2,
};

// Converts at most `srcLength` UTF-16 code units (0: up to the terminator) into `dst`.
CharacterEncodingResult ConvertStringUtf16NativeToUtf8(char* dst, int dstLength, const u16* src, int srcLength);
// The same up to the terminator.
CharacterEncodingResult ConvertStringUtf16NativeToUtf8(char* dst, int dstLength, const u16* src);

}  // namespace util
}  // namespace nn
