#pragma once

// msg::TextWriter (RTTI): the writer a text pane prints a message with; nn::font::TextWriterBase
// for UTF-16 after the writer's own vtable. Its code is not decompiled yet.

#include "nn/font/font_TagProcessorBase.h"
#include "nn/font/font_TextWriterBase.h"
#include "types.h"

namespace gfx {
namespace shapes {
class TextPane;
}
}  // namespace gfx

namespace math {
struct Vec2;
}

namespace msg {

// The tag processor of the message texts (RTTI msg::TagProcessor; vtable 0x7100ebe7a0): it
// handles the game's tags (colours, icons, sizes, ...) while a text is printed or measured.
class TagProcessor : public nn::font::TagProcessorBase<u16> {
public:
    TagProcessor()
        : m_Aligned(false),
          m_SavedCursorX(0.0f),
          m_SavedCursorY(0.0f),
          m_SavedFont(nullptr),
          m_SavedStr(nullptr),
          m_RubyEnabled(true),
          m_RubyScale(1.0f) {}
    // The key function: defined in src/msg/tag_processor.cpp, so message.cpp reaches the vtable through
    // the GOT, as main does. The deleting destructor is 0x71002a69c0.
    ~TagProcessor() override;
    Operation Process(u32 code, nn::font::PrintContext<u16>* context) override;  // 0x71002a5e84
    Operation CalculateRect(nn::font::Rectangle* rect, nn::font::PrintContext<u16>* context,
                            u32 code) override;  // 0x71002a65ec

    // An alignment tag placed the line, at m_LineX.
    bool m_Aligned;
    f32 m_LineX;
    // The writer's colour, cursor, font and text before a ruby (restored by its end tag).
    nn::util::Color4u8 m_SavedColor;
    f32 m_SavedCursorX;
    f32 m_SavedCursorY;
    const nn::font::Font* m_SavedFont;
    const u16* m_SavedStr;
    bool m_RubyEnabled;
    f32 m_RubyScale;  // 1: msg::Manager's ruby scale
};

class TextWriter : public nn::font::TextWriterBase<u16> {
public:
    // A writer of the message font (its constructor is inlined; main builds one on the stack in
    // msg::CalcWindow).
    TextWriter()
        : m_Pane(nullptr),
          m_OriginX(0.0f),
          m_OriginY(0.0f),
          m_BaseScaleX(1.0f),
          m_BaseScaleY(1.0f),
          m_WidthRatio(1.0f) {}
    virtual ~TextWriter();  // 0x71002a4a84

    // Puts the cursor and the origin lines start from at (x, y).
    void setOrigin(f32 x, f32 y) {
        SetCursor(x, y);
        m_OriginX = x;
        m_OriginY = y;
    }
    // Puts the cursor back at the origin.
    void resetCursor() { SetCursor(m_OriginX, m_OriginY); }

    // A copy of the writer's base, which the measuring helpers print into so that the writer's
    // own cursor does not move.
    nn::font::TextWriterBase<u16> copyBase() const { return *this; }

    gfx::shapes::TextPane* m_Pane;  // 0x70: the pane the writer prints
    // Where printing starts: the cursor goes back to it before a text is printed, and a line
    // feed goes back to m_OriginX (layer texts set both).
    f32 m_OriginX;  // 0x78
    f32 m_OriginY;  // 0x7c
    // The scale the style's font size is multiplied by (x also by m_WidthRatio).
    f32 m_BaseScaleX;  // 0x80
    f32 m_BaseScaleY;  // 0x84
    f32 m_WidthRatio;  // 0x88
};
static_assert(sizeof(TextWriter) == 0x90, "TextWriter layout");
static_assert(offsetof(TextWriter, m_Pane) == 0x70, "TextWriter layout");
static_assert(offsetof(TextWriter, m_WidthRatio) == 0x88, "TextWriter layout");

// Sets the writer's font, size, colour and baseline from the style of the text with this label
// (0x71002a2f38), or makes its colour the project's "WHITE" (0x71002a5854).
void SetTextStyle(TextWriter* writer, const char* label);
void SetTextColorWhite(TextWriter* writer);
// The project's "BLACK" or "WHITE" (inlined at the link into wld::btl::ui::UILayer's text
// setters; no copy of its own in main).
nn::util::Color4u8 GetBlackOrWhite(bool black);
// The project's colour `label`.
// FAKE: out of line so that the LMS_Color it passes by address stays in this unit until the link
// inlines it into ui::SetupTextUI (no copy of its own in main); there the escape before the link
// would keep EndPrint from being a tail call.
nn::util::Color4u8 GetColorByLabel(const char* label);

// Widths of texts printed with `writer` (none moves its cursor): `count` lines of `text`
// (`length` units) from line `first` (0x71002a4ce8); the same of the text with this label
// expanded with the two texts (0x71002a4ee4); page `page` (0x71002a5210); the whole text with
// this label in its style (0x71002a53ac); character `index` of the text with this label
// expanded with the number `value` (0x71002a55bc).
f32 CalcLinesWidth(TextWriter* writer, const u16* text, s32 length, s32 first, s32 count);
f32 CalcLabelLinesWidth(TextWriter* writer, const char* label, s32 first, s32 count, const char* arg0,
                        const char* arg1);
f32 CalcPageWidth(TextWriter* writer, const u16* text, s32 length, s32 page);
f32 CalcLabelWidth(TextWriter* writer, const char* label);
f32 CalcCharWidth(TextWriter* writer, const char* label, s32 index, s32 value);
// The width and height of the text with this label (0x71002a5780).
math::Vec2 CalcTextSize(TextWriter* writer, const char* label);

}  // namespace msg
