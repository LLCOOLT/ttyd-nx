#pragma once

// nn::font::CharWriter from the NintendoSDK (RTTI, no virtual functions): draws characters into a
// display string buffer from a cursor position. Only what the message windows use is declared;
// the layout past the cursor and the font is not known, and the size (0x68) is taken from the
// copies the message windows make of a writer. The names of the print brackets are invented
// (NAME_PROVENANCE.md).

#include "nn/font/font_Font.h"
#include "nn/util/util_Color.h"

namespace nn {
namespace font {

struct DispStringBuffer {
    uint8_t pad_00[0x30];
    bool m_Visible;  // 0x30
};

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

    // The setters msg::SetTextStyle uses (their SDK names are not known; NAME_PROVENANCE.md).
    void SetTextColor(nn::util::Color4u8 color) {
        m_TextColors[0] = color;
        m_TextColors[1] = color;
    }
    void SetScale(float x, float y) {
        m_ScaleX = x;
        m_ScaleY = y;
    }
    void SetFontSize(float size) { m_FontSize = size; }
    float GetFontSize() const { return m_FontSize; }
    float GetScaleX() const { return m_ScaleX; }
    float GetScaleY() const { return m_ScaleY; }
    float GetLineSpace() const { return m_LineSpace; }
    void SetCursorX(float x) { m_CursorX = x; }
    // Sets or clears draw flags (msg::TagProcessor's group 3 tags).
    void SetDrawFlags(uint8_t flags, bool set) {
        if (set) {
            m_DrawFlags |= flags;
        } else {
            m_DrawFlags &= ~flags;
        }
    }
    void ClearDrawFlags(uint8_t flags) { m_DrawFlags &= ~flags; }
    // The height of a line of the font at the writer's scale (0x71001b8d7c).
    float GetFontHeight() const;
    void SetFont(const Font* font) { m_pFont = font; }
    void SetLineSpace(float space) { m_LineSpace = space; }
    void SetDrawFlag(uint32_t flag) { m_DrawFlag = flag; }

    DispStringBuffer* GetDispStringBuffer() const { return m_pDispStringBuffer; }

private:
    nn::util::Color4u8 m_TextColors[2];  // 0x0: the top and bottom colours
    uint8_t pad_8[0xc - 0x8];
    float m_ScaleX;  // 0xc
    float m_ScaleY;  // 0x10
    float m_CursorX;  // 0x14
    float m_CursorY;  // 0x18
    uint8_t pad_1c[0x24 - 0x1c];
    float m_FontSize;  // 0x24: the style's font size
    const Font* m_pFont;  // 0x28
    uint8_t pad_30[0x39 - 0x30];
    uint8_t m_DrawFlags;  // 0x39
    uint8_t pad_3a[0x44 - 0x3a];
    float m_LineSpace;  // 0x44: added to each line feed
    uint8_t pad_48[0x50 - 0x48];
    // How the lines are aligned and the text is placed against the cursor (nn::font
    // TextWriterBase draw flags: 0x1/0x2 centre/right the lines, 0x10/0x20 the origin, 0x100 the
    // vertical middle).
    uint32_t m_DrawFlag;  // 0x50
    uint8_t pad_54[0x58 - 0x54];
    DispStringBuffer* m_pDispStringBuffer;  // 0x58
    uint8_t pad_60[0x68 - 0x60];
};

}  // namespace font
}  // namespace nn
