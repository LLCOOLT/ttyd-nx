#pragma once

// nn::font::TextWriterBase<CharType> from the NintendoSDK (RTTI; derived from CharWriter): writes
// texts of CharType characters.

#include "nn/font/font_CharWriter.h"

namespace nn {
namespace font {

template <typename CharType>
class TextWriterBase : public CharWriter {
public:
    // Prints `length` characters of `str` from the cursor, which it moves past them (the UTF-16
    // instance is at 0x710093a1bc). The last three parameters are not identified; the message
    // windows pass 0 and null.
    void PrintImpl(const CharType* str, int length, int flags, float* width, float* height);
};

}  // namespace font
}  // namespace nn
