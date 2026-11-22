#pragma once

// nn::font::Font from the NintendoSDK (RTTI), the base of the game's fonts. Only what the message
// code calls is declared; the class is not laid out.

#include <stdint.h>

#include "nn/font/font_CharStrmReader.h"

namespace nn {
namespace font {

class Font {
public:
    virtual ~Font();

    // A reader for UTF-16 texts in the font's encoding (0x71001b9270; the argument only picks
    // the overload).
    const CharStrmReader GetCharStrmReader(uint16_t dummy) const;
};

}  // namespace font
}  // namespace nn
