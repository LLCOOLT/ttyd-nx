#pragma once

// nn::font::Font from the NintendoSDK (RTTI), the base of the game's fonts. Only what the message
// code calls is declared; the class is not laid out.

#include <stddef.h>
#include <stdint.h>

#include "nn/font/font_CharStrmReader.h"

#include "nn/font/font_RuntimeTypeInfo.h"

namespace nn {
namespace font {

struct Glyph {
    const void* pTexture;        // 0x00
    int16_t left;                // 0x08
    uint16_t glyphWidth;         // 0x0a
    uint16_t charWidth;          // 0x0c
    uint16_t widthsPad;          // 0x0e
    uint16_t cellWidth;          // 0x10
    uint16_t cellHeight;         // 0x12
    uint16_t texWidth;           // 0x14
    uint16_t texHeight;          // 0x16
    uint16_t cellX;              // 0x18
    uint16_t cellY;              // 0x1a
    uint16_t texFormat;          // 0x1c
    uint8_t isLinear;            // 0x1e
    uint8_t sheetIndex;          // 0x1f
    const void* pTextureObject;  // 0x20
    int16_t baselinePos;         // 0x28
    uint8_t pad2a[6];            // 0x2a..0x2f
};
static_assert(sizeof(Glyph) == 0x30, "Glyph layout");
static_assert(offsetof(Glyph, texHeight) == 0x16, "Glyph layout");
static_assert(offsetof(Glyph, baselinePos) == 0x28, "Glyph layout");

class Font {
public:
    NN_FONT_RUNTIME_TYPEINFO_ROOT()  // slot 0 (+0x00; the SDK copy is 0x71001b92b0)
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
    virtual void Slot12();                           // slot 12 (+0x60)
    virtual void Slot13();                           // slot 13 (+0x68)
    virtual void Slot14();                           // slot 14 (+0x70)
    // The character drawn for those neither font has (virtual slot 15, +0x78).
    virtual void SetAlternateChar(uint32_t code);
    virtual int GetCharWidth(uint32_t c) const;       // slot 16 (+0x80)
    virtual void Slot17();                            // slot 17 (+0x88)
    virtual bool GetGlyph(Glyph* glyph, uint32_t c) const;  // slot 18 (+0x90)
    virtual bool HasGlyph(uint32_t c) const;          // slot 19 (+0x98)
    // Two queries the base answers with HasGlyph (slots 20/21, +0xa0/+0xa8; SDK names unknown).
    // Emitted with font::_ResFont's vtable (0x710023364c, 0x7100233658); PairFont overrides 21.
    virtual bool Slot20(uint32_t c) const { return HasGlyph(c); }
    virtual bool Slot21(uint32_t c) const { return HasGlyph(c); }
    virtual int GetKerning(uint32_t c0, uint32_t c1) const;  // slot 22 (+0xb0)
    virtual int GetCharacterCode() const;             // slot 23 (+0xb8)
    virtual int GetBaselinePos() const;               // slot 24 (+0xc0)
    virtual void Slot25();                            // slot 25 (+0xc8)
    virtual void Slot26();                            // slot 26 (+0xd0)
    virtual void Slot27();                            // slot 27 (+0xd8)
    virtual void Slot28();                            // slot 28 (+0xe0)
    virtual void Slot29();                            // slot 29 (+0xe8)
    virtual void Slot30();                            // slot 30 (+0xf0)
    virtual void Slot31();                            // slot 31 (+0xf8)
    virtual void Slot32();                            // slot 32 (+0x100)
    // Whether glyphs carry a border (slot 33, +0x108; the base's copy 0x71001b9314).
    virtual bool IsBorderEffectEnabled() const { return false; }

    // Readers for char (0x71001b91fc) and UTF-16 (0x71001b9270) texts; the int overload keeps
    // existing `GetCharStrmReader(0)` callers unambiguous.
    const CharStrmReader GetCharStrmReader(char dummy) const;
    const CharStrmReader GetCharStrmReader(uint16_t dummy) const;
    const CharStrmReader GetCharStrmReader(int dummy) const {
        return GetCharStrmReader(static_cast<uint16_t>(dummy));
    }
};

// Two fonts in one: the characters the primary font lacks come from the alternate one (0x28
// bytes; statically linked).
class PairFont : public Font {
public:
    PairFont();  // 0x71001b9ae8
    ~PairFont() override;
    // Sets the two fonts (0x71001b9b24).
    void SetFont(Font* primary, Font* alternate);
    // The character drawn for those neither font has (0x71001b9f0c).
    void SetAlternateChar(uint32_t code) override;
    // Whether either font has the character (0x71001ba1f4: PairFont's override of vtable slot 21,
    // Font::Slot21). Declared plain, under its own name, so that the vtable is not changed and the
    // call stays direct; the code is a uint32_t, zero-extended by the caller as in main.
    bool Slot21Direct(uint32_t code) const;

    u8 storage_08[0x28 - 0x8];
};
static_assert(sizeof(PairFont) == 0x28, "PairFont layout");

}  // namespace font
}  // namespace nn
