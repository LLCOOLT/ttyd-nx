#pragma once

// nn::font::TagProcessorBase<CharType> from the NintendoSDK (RTTI): handles the tags of a text
// being printed or measured. Slot 0 returns the class's runtime type information (a function-local
// static, 0x71002a696c for UTF-16), the destructors follow, then Process and CalculateRect; only
// what msg::TagProcessor overrides is declared.

#include "nn/font/font_TextWriterBase.h"

namespace nn {
namespace font {

template <typename CharType>
class TagProcessorBase {
public:
    // What the writer does after a tag.
    enum Operation {
        Operation_Default = 0,
        Operation_NoCharSpace = 1,
        Operation_CharSpace = 2,
        Operation_NextLine = 3,
        Operation_EndDraw = 4,
    };

    TagProcessorBase();  // 0x71001bc3d4
    virtual const void* GetRuntimeTypeInfo() const;
    virtual ~TagProcessorBase();  // 0x71001bc3e8
    virtual Operation Process(uint16_t code, PrintContext<CharType>* context);
    virtual Operation CalculateRect(Rectangle* rect, PrintContext<CharType>* context, uint16_t code);
};

}  // namespace font
}  // namespace nn
