#pragma once

// nn::util::BitArray from the NintendoSDK (imported by main). gfx::Manager's descriptor slot
// bits are one (a word pointer and a bit count).

#include "types.h"

namespace nn {
namespace util {

class BitArray {
public:
    void reset();  // clears every bit

private:
    u64* m_Words;
    s32 m_Count;
};

}  // namespace util
}  // namespace nn
