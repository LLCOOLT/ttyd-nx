#pragma once

// nn::gfx GPU addresses and shader stages from the NintendoSDK.

#include "types.h"

namespace nn {
namespace gfx {

enum ShaderStage {
    ShaderStage_Vertex = 0,
    ShaderStage_Hull = 1,
    ShaderStage_Domain = 2,
    ShaderStage_Geometry = 3,
    ShaderStage_Pixel = 4,
    ShaderStage_Compute = 5,
};

// An address in GPU memory (the buffers' GetGpuAddress fills the first word and clears the second).
class GpuAddress {
public:
    GpuAddress() : m_Value(0), m_Reserved(0) {}

    // The address's data, as the SDK's ToData() gives it.
    struct DataType {
        u64 value;
        u64 reserved;
    };
    DataType* ToData() { return reinterpret_cast<DataType*>(this); }
    const DataType* ToData() const { return reinterpret_cast<const DataType*>(this); }

private:
    u64 m_Value;
    u64 m_Reserved;
};

}  // namespace gfx
}  // namespace nn
