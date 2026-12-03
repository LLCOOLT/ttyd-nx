#pragma once

// nn::font::TextWriterBase<CharType> from the NintendoSDK (RTTI; derived from CharWriter): writes
// texts of CharType characters.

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
    const CharType* str;  // the text after the tag being handled
    uint8_t pad_10[0x18 - 0x10];
    float xOrigin;  // where a line starts
};

template <typename CharType>
class TagProcessorBase;

template <typename CharType>
class TextWriterBase : public CharWriter {
public:
    // The tag processor the writer hands its tags to.
    void SetTagProcessor(TagProcessorBase<CharType>* processor);

    // Prints `length` characters of `str` from the cursor, returning the width printed (the UTF-16
    // instance is at 0x710093a128).
    float Print(const CharType* str, int length);
    // Prints `length` characters of `str` from the cursor, which it moves past them, and returns
    // the width printed (the UTF-16 instance is at 0x710093a1bc). The last three parameters are
    // not identified; the message windows pass 0 and null.
    float PrintImpl(const CharType* str, int length, int flags, float* width, float* height);
    // The rectangle `length` characters of `str` take (the UTF-16 instance is at 0x71009399e8).
    void CalcStringRect(Rectangle* rect, const CharType* str, int length) const;
};

}  // namespace font
}  // namespace nn
