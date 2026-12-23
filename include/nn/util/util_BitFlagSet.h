#pragma once

// nn::util::BitFlagSet: a set of N flags named by a tag type, stored in 32-bit words. Only what
// the game uses is declared. It is passed and returned by value in a register.

#include <stdint.h>

namespace nn {
namespace util {

template <int N, typename Tag>
struct BitFlagSet {
    typedef uint32_t StorageT;

    BitFlagSet() = default;
    BitFlagSet(StorageT bits) { _storage[0] = bits; }

    /** The flags of `mask` that are set. */
    StorageT operator&(StorageT mask) const { return _storage[0] & mask; }

    StorageT _storage[(N + 31) / 32];
};

}  // namespace util
}  // namespace nn
