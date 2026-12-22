#pragma once

// nn::font::TagProcessorBase<CharType> from the NintendoSDK (RTTI): handles the tags of a text
// being printed or measured. Slot 0 returns the class's runtime type information (a function-local
// static, 0x71002a696c for UTF-16), the destructors follow, then Process, CalculateRect,
// AcquireLineHeight, and the Begin/End print and rect-calculation hooks.

#include "nn/font/font_RuntimeTypeInfo.h"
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
    NN_FONT_RUNTIME_TYPEINFO_ROOT()
    virtual ~TagProcessorBase();  // 0x71001bc3e8
    virtual Operation Process(uint32_t code, PrintContext<CharType>* context);
    virtual Operation CalculateRect(Rectangle* rect, PrintContext<CharType>* context, uint32_t code);
    virtual float AcquireLineHeight(const TextWriterBase<CharType>* writer) const;
    virtual void BeginPrint(PrintContext<CharType>* context);
    virtual void EndPrint(PrintContext<CharType>* context);
    virtual void BeginCalculateRect(PrintContext<CharType>* context);
    virtual void EndCalculateRect(PrintContext<CharType>* context);
    virtual void BeginPrint(const TextWriterBase<CharType>* writer, const CharType* begin, const CharType* end);
    virtual void EndPrint(const TextWriterBase<CharType>* writer, const CharType* begin, const CharType* end);
    virtual void BeginCalculateRect(const TextWriterBase<CharType>* writer, const CharType* begin, const CharType* end);
    virtual void EndCalculateRect(const TextWriterBase<CharType>* writer, const CharType* begin, const CharType* end);
};

// A tag processor for the SDK's extended tags (codes 0x0e/0x0f; RTTI): Process and CalculateRect
// both hand the tag to one SDK member (char 0x71001b93d0, UTF-16 0x71001b9784), CalculateRect with
// the rectangle to fill. TextWriterBase keeps a default instance of it (m_DefaultExtendedTagProcessor).
template <typename CharType>
class ExtendedTagProcessorBase : public TagProcessorBase<CharType> {
public:
    using Operation = typename TagProcessorBase<CharType>::Operation;

    NN_FONT_RUNTIME_TYPEINFO(TagProcessorBase<CharType>)
    Operation Process(uint32_t code, PrintContext<CharType>* context) override {
        return ProcessImpl(code, context, nullptr);
    }
    Operation CalculateRect(Rectangle* rect, PrintContext<CharType>* context, uint32_t code) override {
        return ProcessImpl(code, context, rect);
    }

private:
    // Handles an extended tag; `rect` is null when printing (SDK, not built).
    Operation ProcessImpl(uint32_t code, PrintContext<CharType>* context, Rectangle* rect);
};

}  // namespace font
}  // namespace nn
