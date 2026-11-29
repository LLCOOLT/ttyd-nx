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
    // The height of a line (virtual slot 11 in main; declared plain here so that the vtable is
    // not changed).
    int GetLineFeed() const;
};

// Two fonts in one: the characters the primary font lacks come from the alternate one (0x28
// bytes; statically linked).
class PairFont : public Font {
public:
    PairFont();  // 0x71001b9ae8
    ~PairFont() override;
    // Sets the two fonts (0x71001b9b24).
    void SetFont(const Font* primary, const Font* alternate);
    // The character drawn for those neither font has (0x71001b9f0c).
    void SetAlternateChar(uint16_t code);
    // Whether either font has the character (0x71001ba1f4; a virtual of nn::font::Font, declared
    // plain here so that the vtable is not changed).
    bool HasGlyph(uint16_t code) const;

    u8 storage_08[0x28 - 0x8];
};

}  // namespace font
}  // namespace nn
