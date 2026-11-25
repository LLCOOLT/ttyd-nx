#pragma once

// nn::font::CharWriter from the NintendoSDK (RTTI, no virtual functions): draws characters into a
// display string buffer from a cursor position. Only what the message windows use is declared;
// the layout past the cursor and the font is not known, and the size (0x68) is taken from the
// copies the message windows make of a writer. The names of the print brackets are invented
// (NAME_PROVENANCE.md).

#include "nn/font/font_Font.h"

namespace nn {
namespace font {

class CharWriter {
public:
    // Empty in this build (0x71001b8d40).
    ~CharWriter();

    // Empties the display string buffer before characters are printed (0x71001b90c8), and ends
    // the print (0x71001b90d4, empty in this build).
    void StartPrint();
    void EndPrint();

    const Font* GetFont() const { return m_pFont; }

    void SetCursor(float x, float y) {
        m_CursorX = x;
        m_CursorY = y;
    }
    float GetCursorX() const { return m_CursorX; }
    float GetCursorY() const { return m_CursorY; }

private:
    uint8_t pad_0[0x14];
    float m_CursorX;  // 0x14
    float m_CursorY;  // 0x18
    uint8_t pad_1c[0x28 - 0x1c];
    const Font* m_pFont;  // 0x28
    uint8_t pad_30[0x68 - 0x30];
};

}  // namespace font
}  // namespace nn
