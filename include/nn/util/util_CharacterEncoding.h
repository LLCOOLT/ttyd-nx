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
CharacterEncodingResult ConvertStringUtf16NativeToUtf8(char* dst, int dstLength, __attribute__((noescape)) const u16* src);
// Converts UTF-8 up to the terminator into at most `dstLength` UTF-16 code units at `dst`.
CharacterEncodingResult ConvertStringUtf8ToUtf16Native(u16* dst, int dstLength, const char* src);
// The same for at most `srcLength` bytes of `src`.
CharacterEncodingResult ConvertStringUtf8ToUtf16Native(u16* dst, int dstLength, const char* src, int srcLength);
// The UTF-16 code units `srcLength` bytes of UTF-8 at `src` make.
CharacterEncodingResult GetLengthOfConvertedStringUtf8ToUtf16Native(int* outLength, const char* src, int srcLength);
// The UTF-8 bytes `srcLength` UTF-16 code units of `src` make.
CharacterEncodingResult GetLengthOfConvertedStringUtf16NativeToUtf8(int* outLength, const u16* src, int srcLength);

}  // namespace util
}  // namespace nn
