#pragma once

// nn::gfx enumerations from the NintendoSDK that more than one class uses.

namespace nn {
namespace gfx {

// A channel format (high byte) and a type (low byte).
enum ImageFormat {
    ImageFormat_R8_Unorm = 0x0201,
    ImageFormat_R8_G8_Unorm = 0x0901,
    ImageFormat_R16_Float = 0x0a05,
    ImageFormat_R8_G8_B8_A8_Unorm = 0x0b01,
    ImageFormat_R10_G10_B10_A2_Unorm = 0x0e01,
    ImageFormat_R11_G11_B10_Float = 0x0f05,
    ImageFormat_R32_Float = 0x1205,
    ImageFormat_R16_G16_B16_A16_Float = 0x1505,
};

}  // namespace gfx
}  // namespace nn
