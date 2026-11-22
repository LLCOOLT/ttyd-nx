#pragma once

// String helpers of the NintendoSDK's nn::util. They are; the bodies
// here are rebuilt from the game's inlined copies.

namespace nn {
namespace util {

// Copies at most `count - 1` characters of `src` to `dst` and terminates it; returns the length
// of `src`.
template <typename T>
inline int Strlcpy(T* dst, const T* src, int count) {
    const T* cur = src;
    while (--count && *cur) {
        *dst++ = *cur++;
    }
    *dst = 0;
    while (*cur++) {
    }
    return static_cast<int>(cur - src - 1);
}

}  // namespace util
}  // namespace nn
