#pragma once

// msg::TextWriter (RTTI): the writer a text pane prints a message with; nn::font::TextWriterBase
// for UTF-16 after the writer's own vtable. Its code is not decompiled yet.

#include "nn/font/font_TextWriterBase.h"
#include "types.h"

namespace msg {

class TextWriter : public nn::font::TextWriterBase<u16> {
public:
    virtual ~TextWriter();  // 0x71002a4a84
};

}  // namespace msg
