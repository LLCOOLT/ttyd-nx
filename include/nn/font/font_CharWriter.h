#pragma once

// nn::font::CharWriter from the NintendoSDK (RTTI, no virtual functions): draws characters into a
// display string buffer from a cursor position. Only what the message windows use is declared;
// the layout past the cursor and the font is not known, and the size (0x68) is taken from the
// copies the message windows make of a writer. The names of the print brackets are invented
// (NAME_PROVENANCE.md).

#include <stddef.h>

#include "nn/font/font_Font.h"
#include "nn/gfx/gfx_Variation.h"
#include "nn/util/util_Color.h"

namespace nn {
namespace gfx {
template <class TTarget>
class TDevice;
typedef TDevice<DefaultApi> Device;
}  // namespace gfx

namespace font {

struct DispStringBuffer {
    struct InitializeArg {
        void* pDrawBuffer;      // 0x00
        uint8_t pad_08[0x10 - 0x08];
        uint32_t charCountMax;  // 0x10
        uint8_t pad_14[0x18 - 0x14];
    };

    DispStringBuffer();   // 0x71001b90d8
    ~DispStringBuffer();  // 0x71001b9110
    void Finalize(nn::gfx::Device* device);  // 0x71001b9184

    static size_t GetRequiredMemorySize(const InitializeArg& arg);  // 0x71001b9198
    void Initialize(nn::gfx::Device* device, const InitializeArg& arg);  // 0x71001b9114

    uint8_t pad_00[0x30];
    bool m_Visible;  // 0x30
    uint8_t pad_31[0x34 - 0x31];
    float m_Alpha;   // 0x34
};
static_assert(sizeof(DispStringBuffer) == 0x38, "DispStringBuffer layout");
static_assert(offsetof(DispStringBuffer, m_Alpha) == 0x34, "DispStringBuffer layout");
static_assert(sizeof(DispStringBuffer::InitializeArg) == 0x18, "DispStringBuffer::InitializeArg layout");
static_assert(offsetof(DispStringBuffer::InitializeArg, charCountMax) == 0x10,
              "DispStringBuffer::InitializeArg layout");

class CharWriter {
public:
    CharWriter();  // 0x71001b8d10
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
    void SetTextColors(const nn::util::Color4u8& top, const nn::util::Color4u8& bottom) {
        m_TextColors[0] = top;
        m_TextColors[1] = bottom;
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
    void SetCursorY(float y) { m_CursorY = y; }
    // Sets or clears draw flags (msg::TagProcessor's group 3 tags).
    void SetDrawFlags(uint8_t flags, bool set) {
        if (set) {
            m_DrawFlags |= flags;
        } else {
            m_DrawFlags &= ~flags;
        }
    }
    void ClearDrawFlags(uint8_t flags) { m_DrawFlags &= ~flags; }
    uint8_t GetDrawFlags() const { return m_DrawFlags; }
    void SetDrawFlagsRaw(uint8_t flags) { m_DrawFlags = flags; }
    // The height and ascent of a line of the font at the writer's scale (0x71001b8d7c, 0x71001b8db4).
    float GetFontHeight() const;
    float GetFontAscent() const;
    float PrintGlyph(const Glyph* glyph);
    void SetFont(const Font* font) { m_pFont = font; }
    void SetCharSpace(float space) { m_CharSpace = space; }
    void SetLineSpace(float space) { m_LineSpace = space; }
    void SetDrawFlag(uint32_t flag) { m_DrawFlag = flag; }

    void SetDispStringBuffer(DispStringBuffer* buffer) { m_pDispStringBuffer30 = buffer; }
    DispStringBuffer* GetDispStringBuffer() const { return m_pDispStringBuffer; }

protected:
    nn::util::Color4u8 m_TextColors[2];  // 0x0: the top and bottom colours
    uint8_t pad_8[0xc - 0x8];
    float m_ScaleX;  // 0xc
    float m_ScaleY;  // 0x10
    float m_CursorX;  // 0x14
    float m_CursorY;  // 0x18
    uint8_t pad_1c[0x20 - 0x1c];
    float m_FixedWidth;  // 0x20
    float m_FontSize;  // 0x24: the style's font size
    const Font* m_pFont;  // 0x28
    DispStringBuffer* m_pDispStringBuffer30;  // 0x30
    bool m_IsWidthFixed;                      // 0x38
    uint8_t m_DrawFlags;  // 0x39
    uint8_t pad_3a[0x3c - 0x3a];
    float m_WidthLimit;   // 0x3c
    float m_CharSpace;  // 0x40: extra spacing between characters
    float m_LineSpace;  // 0x44: added to each line feed
    float m_Reserved48;     // 0x48
    int32_t m_TabWidth;     // 0x4c
    // How the lines are aligned and the text is placed against the cursor (nn::font
    // TextWriterBase draw flags: 0x1/0x2 centre/right the lines, 0x10/0x20 the origin, 0x100 the
    // vertical middle).
    uint32_t m_DrawFlag;  // 0x50
    uint8_t pad_54[0x58 - 0x54];
    union {
        DispStringBuffer* m_pDispStringBuffer;  // 0x58
        void* m_pTagProcessor;                  // 0x58
    };
    uint8_t m_Reserved60;   // 0x60
    uint8_t m_Reserved61;   // 0x61
    uint8_t m_Reserved62;   // 0x62
    uint8_t pad_63[0x68 - 0x63];
};
static_assert(sizeof(CharWriter) == 0x68, "CharWriter layout");

}  // namespace font
}  // namespace nn
