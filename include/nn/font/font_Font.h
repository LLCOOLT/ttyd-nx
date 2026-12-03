#pragma once

// nn::font::Font from the NintendoSDK (RTTI), the base of the game's fonts. Only what the message
// code calls is declared; the class is not laid out.

#include <stdint.h>

#include "nn/font/font_CharStrmReader.h"

namespace nn {
namespace font {

class Font {
public:
    virtual const void* GetRuntimeTypeInfo() const;  // slot 0 (+0x00)
    virtual ~Font();                                 // slots 1-2 (+0x08/+0x10)
    virtual void Finalize();                         // slot 3 (+0x18)
    virtual int GetWidth() const;                    // slot 4 (+0x20)
    virtual int GetHeight() const;                   // slot 5 (+0x28)
    virtual int GetAscent() const;                   // slot 6 (+0x30)
    virtual int GetDescent() const;                  // slot 7 (+0x38)
    virtual int GetMaxCharWidth() const;             // slot 8 (+0x40)
    virtual int GetType() const;                     // slot 9 (+0x48)
    virtual int GetTextureFormat() const;            // slot 10 (+0x50)
    // The height of a line (virtual slot 11, +0x58).
    virtual int GetLineFeed() const;

    // A reader for UTF-16 texts in the font's encoding (0x71001b9270; the argument only picks
    // the overload).
    const CharStrmReader GetCharStrmReader(uint16_t dummy) const;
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
