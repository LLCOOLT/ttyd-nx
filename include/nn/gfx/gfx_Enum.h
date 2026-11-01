#pragma once

// nn::gfx enumerations from the NintendoSDK that more than one class uses.

namespace nn {
namespace gfx {

// A channel format (high byte) and a type (low byte).
enum ImageFormat {
    ImageFormat_R8_Unorm = 0x0201,
    ImageFormat_R16_Float = 0x0a05,
    ImageFormat_R8_G8_B8_A8_Unorm = 0x0b01,
    ImageFormat_R16_G16_B16_A16_Float = 0x1505,
};

}  // namespace gfx
}  // namespace nn
