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
    /** The descriptor index (NVN keeps the index in the slot; gfx::ExtraMaterials::update). */
    int GetIndex() const { return static_cast<int>(m_Value); }
    bool operator==(const DescriptorSlot& other) const { return m_Value == other.m_Value; }
    bool operator!=(const DescriptorSlot& other) const { return m_Value != other.m_Value; }

    /** The slot's data, as the SDK's ToData() gives it. */
    struct DataType {
        u64 value;
    };
    DataType* ToData() { return reinterpret_cast<DataType*>(this); }
    const DataType* ToData() const { return reinterpret_cast<const DataType*>(this); }

private:
    u64 m_Value;
};

}  // namespace gfx
}  // namespace nn
