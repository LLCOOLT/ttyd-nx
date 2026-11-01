#pragma once

// nn::gfx descriptor slots from the NintendoSDK: the index of a texture or sampler in a descriptor
// pool, all ones while the slot is invalid.

#include "types.h"

namespace nn {
namespace gfx {

class DescriptorSlot {
public:
    static const u64 InvalidValue = ~0ull;

    DescriptorSlot() : m_Value(InvalidValue) {}

    bool IsValid() const { return m_Value != InvalidValue; }

private:
    u64 m_Value;
};

}  // namespace gfx
}  // namespace nn
