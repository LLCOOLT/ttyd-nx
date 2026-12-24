#pragma once

// nn::gfx enumerations from the NintendoSDK that more than one class uses.

namespace nn {
namespace gfx {

/** A channel format (high byte) and a type (low byte). */
enum ImageFormat {
    ImageFormat_R8_Unorm = 0x0201,
    ImageFormat_R8_G8_Unorm = 0x0901,
    ImageFormat_R16_Float = 0x0a05,
    ImageFormat_D16_Unorm = 0x0a07,
    ImageFormat_R8_G8_B8_A8_Unorm = 0x0b01,
    ImageFormat_R10_G10_B10_A2_Unorm = 0x0e01,
    ImageFormat_R11_G11_B10_Float = 0x0f05,
    ImageFormat_R16_G16_Float = 0x1205,
    ImageFormat_D24_Unorm_S8_Uint = 0x1307,
    ImageFormat_R32_Uint = 0x1403,
    ImageFormat_D32_Float = 0x1407,
    ImageFormat_R16_G16_B16_A16_Float = 0x1505,
    ImageFormat_R32_G32_Float = 0x1705,
};

/** The formats of vertex attributes (only the float vectors the game's layouts use). */
enum AttributeFormat {
    AttributeFormat_32_32_Float = 0x1705,
    AttributeFormat_32_32_32_Float = 0x1805,
    AttributeFormat_32_32_32_32_Float = 0x1905,
};

/** The SDK's primitive topologies and index formats: the values that the game uses. */
enum PrimitiveTopology {
    PrimitiveTopology_TriangleList = 3,
    PrimitiveTopology_TriangleStrip = 4,
    PrimitiveTopology_PatchList = 9,
};

enum IndexFormat {
    IndexFormat_Uint16 = 1,
    IndexFormat_Uint32 = 2,
};

}  // namespace gfx
}  // namespace nn
