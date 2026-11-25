#pragma once

// gfx::shapes::TextPane (RTTI; derived from gfx::ShapeObj): the pane of a layout that shows a
// text (constructor 0x7100274c30). Only what the message windows use is declared.

#include "gfx/handle.h"
#include "types.h"

namespace msg {
class TextWriter;
}

namespace gfx {
namespace shapes {

// The handle base is gfx::ShapeObj's (its list node follows at 0x10).
class TextPane : public HandlePtr {
public:
    u8 pad_10[0x40 - 0x10];
    msg::TextWriter* m_Writer;  // 0x40: prints the pane's text
    u8 pad_48[0x200 - 0x48];
    bool m_Clip;  // 0x200: the text is cut to the pane while a message page scrolls in
    u8 pad_201[0x3d0 - 0x201];
    // Per-character work the message window clears when a page starts.
    u8 m_CharWork[0x180];  // 0x3d0
};

}  // namespace shapes
}  // namespace gfx
