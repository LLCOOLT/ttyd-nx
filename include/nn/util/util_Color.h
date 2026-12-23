#pragma once

// nn::util::Color4u8 and nn::util::Color4f from the NintendoSDK. The constants are imported data
// (reached through the GOT); the game's script types util::Color4u8 and util::Color4f derive
// from these classes.

#include <arm_neon.h>
#include <stdint.h>

namespace nn {
namespace util {

/** An 8-bit RGBA colour. */
class Color4u8 {
public:
    static const Color4u8 ConstantBlack;
    static const Color4u8 ConstantGray;
    static const Color4u8 ConstantWhite;
    static const Color4u8 ConstantRed;
    static const Color4u8 ConstantGreen;
    static const Color4u8 ConstantBlue;
    static const Color4u8 ConstantYellow;
    static const Color4u8 ConstantMagenta;
    static const Color4u8 ConstantCyan;

    // Gamma exponents from linear to sRGB space and back.
    static const float SrgbDefault;
    static const float LinearDefault;

    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

/** A floating-point RGBA colour held in one NEON register, channels nominally in [0, 1]. */
class Color4f {
public:
    static const Color4f ConstantBlack;
    static const Color4f ConstantGray;
    static const Color4f ConstantWhite;
    static const Color4f ConstantRed;
    static const Color4f ConstantGreen;
    static const Color4f ConstantBlue;
    static const Color4f ConstantYellow;
    static const Color4f ConstantMagenta;
    static const Color4f ConstantCyan;

    static const float SrgbDefault;
    static const float LinearDefault;

    // Red, green, blue and alpha in lanes 0 to 3.
    float32x4_t v;
};

}  // namespace util
}  // namespace nn
