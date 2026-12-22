#pragma once

// nn::font::TextWriterBase<CharType> from the NintendoSDK (RTTI; derived from CharWriter): writes
// texts of CharType characters.

#include <cfloat>

#include "nn/font/font_CharWriter.h"

namespace nn {
namespace font {

// A rectangle of a text, in the writer's coordinates.
struct Rectangle {
    float left;
    float top;
    float right;
    float bottom;

    float GetWidth() const { return right - left; }
    float GetHeight() const { return bottom - top; }
};

// The state a tag processor gets for the text being printed (nn::font::PrintContext; only what
// msg::TagProcessor reads is mapped).
template <typename CharType>
class TextWriterBase;
template <typename CharType>
struct PrintContext {
    TextWriterBase<CharType>* writer;
    const CharType* str;     // 0x08: the text after the tag being handled
    const CharType* strEnd;  // 0x10
    float xOrigin;           // 0x18: where a line starts
    float yOrigin;           // 0x1c
    float scaleX;            // 0x20
    float scaleY;            // 0x24
    uint32_t flags;          // 0x28
    uint32_t prevChar;       // 0x2c
};

template <typename CharType>
class TagProcessorBase;
template <typename CharType>
class ExtendedTagProcessorBase;

template <typename CharType>
class TextWriterBase : public CharWriter {
public:
    TextWriterBase() {
        m_WidthLimit = FLT_MAX;
        m_CharSpace = 0.0f;
        m_LineSpace = 0.0f;
        m_Reserved48 = 0.0f;
        m_TabWidth = 4;
        m_DrawFlag = 0;
        m_pTagProcessor = &m_DefaultTagProcessor;
        m_Reserved60 = 0;
        m_Reserved61 = 0;
        m_Reserved62 = 0;
        SetFontSize(1.0f);
    }
    ~TextWriterBase();

    // The tag processor the writer hands its tags to.
    void SetTagProcessor(TagProcessorBase<CharType>* processor) { m_pTagProcessor = processor; }

    static TagProcessorBase<CharType> m_DefaultTagProcessor;
    // Not referenced by any code of the game; constructed by the explicit instantiations
    // (0x71009398f0, 0x710093adc0).
    static ExtendedTagProcessorBase<CharType> m_DefaultExtendedTagProcessor;

    // Height of a single line (font linefeed * scaleY + m_LineSpace; 0x710093854c, 0x7100939954).
    float GetLineHeight() const;
    // Restores the tag processor to `m_DefaultTagProcessor` (0x7100938598, 0x71009399a0).
    void ResetTagProcessor();
    // Width of `length` characters of `str` (0x71009385a8, 0x71009399b0).
    float CalcStringWidth(const CharType* str, int length) const;
    // Prints `length` characters of `str` from the cursor, returning the width printed (the UTF-16
    // instance is at 0x710093a128).
    float Print(const CharType* str, int length);
    // Prints `length` characters of `str` from the cursor, which it moves past them, and returns
    // the width printed (the UTF-16 instance is at 0x710093a1bc). The last three parameters are
    // not identified; the message windows pass 0 and null.
    float PrintImpl(const CharType* str, int length, int flags, float* width, float* height);
    // The rectangle `length` characters of `str` take (the UTF-16 instance is at 0x71009399e8).
    void CalcStringRect(Rectangle* rect, const CharType* str, int length) const;
    // Measures one line of `str`, advancing `*pStr` past what was consumed (0x71009386c0,
    // 0x7100939b18; FIXME: functions.csv labels the second pointer as non-pointer-to-pointer EPK*i).
    bool CalcStringRectImpl(Rectangle* rect, const CharType** pStr, int length);
};

namespace detail {
// Returns false for zero-width and bidirectional Unicode formatting characters in U+2000..U+2069
// (0x7100939820).
bool IsDrawableCharacter(uint32_t c);
}  // namespace detail

}  // namespace font
}  // namespace nn
