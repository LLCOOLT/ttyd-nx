#pragma once

// msg::TextWriter (RTTI): the writer a text pane prints a message with; nn::font::TextWriterBase
// for UTF-16 after the writer's own vtable.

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

/** The units of a text: the font library calls them u16, the expanded texts and the literals char16_t. */
inline const u16* AsU16(const char16_t* text) { return reinterpret_cast<const u16*>(text); }
inline u16* AsU16(char16_t* text) { return reinterpret_cast<u16*>(text); }
inline const char16_t* AsChar16(const u16* text) { return reinterpret_cast<const char16_t*>(text); }
inline char16_t* AsChar16(u16* text) { return reinterpret_cast<char16_t*>(text); }

/**
 * nn::font::CharWriter::SetDrawFlag's bits: how the lines of a text lie in its box (left without any), and which
 * point of the box the cursor names (its top left without any). ORIGIN_BASELINE is the first line's base.
 */
const u32 DRAW_FLAG_NONE = 0;
const u32 DRAW_FLAG_ALIGN_CENTER = 0x1;
const u32 DRAW_FLAG_ALIGN_RIGHT = 0x2;
const u32 DRAW_FLAG_ORIGIN_CENTER = 0x10;
const u32 DRAW_FLAG_ORIGIN_RIGHT = 0x20;
const u32 DRAW_FLAG_ORIGIN_MIDDLE = 0x100;
const u32 DRAW_FLAG_ORIGIN_BASELINE = 0x300;
const u32 DRAW_FLAG_CENTERED = DRAW_FLAG_ALIGN_CENTER | DRAW_FLAG_ORIGIN_CENTER | DRAW_FLAG_ORIGIN_MIDDLE;

/**
 * The tag processor of the message texts (RTTI msg::TagProcessor; vtable): it handles the game's tags
 * (colours, icons, sizes, ...) while a text is printed or measured.
 */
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
    // Defined in src/msg/tag_processor.cpp, which holds the class's code.
    ~TagProcessor() override;
    Operation Process(u32 code, nn::font::PrintContext<u16>* context) override;
    Operation CalculateRect(nn::font::Rectangle* rect, nn::font::PrintContext<u16>* context,
                            u32 code) override;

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
    // A writer of the message font.
    TextWriter()
        : m_Pane(nullptr),
          m_OriginX(0.0f),
          m_OriginY(0.0f),
          m_BaseScaleX(1.0f),
          m_BaseScaleY(1.0f),
          m_WidthRatio(1.0f) {}
    virtual ~TextWriter();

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

    // What handles the tags of the text: a msg::TagProcessor for the game's texts.
    auto* getTagProcessor() const { return m_pTagProcessor; }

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

/**
 * Sets the writer's font, size, colour and baseline from the style of the text with this label, or makes its
 * colour the project's "WHITE".
 */
void SetTextStyle(TextWriter* writer, const char* label);
void SetTextColorWhite(TextWriter* writer);
/** The project's "BLACK" or "WHITE", for wld::btl::ui::UILayer's texts. */
nn::util::Color4u8 GetBlackOrWhite(bool black);
/** The project's colour `label`. */
// The message project's colour called `label`.
// FAKE: a function of its own, not inline: ui::SetupTextUI then ends in a jump to its last call, as in the
// original.
nn::util::Color4u8 GetColorByLabel(const char* label);

/**
 * These print at the cursor of `writer`, move it past the text and return the width printed: `count` lines of
 * `text` (`length` units) from line `first`; the same of the text with this label expanded with the two texts;
 * page `page`; the whole text with this label in its style; character `index` of the text with this label
 * expanded with the number `value`.
 */
f32 CalcLinesWidth(TextWriter* writer, const u16* text, s32 length, s32 first, s32 count);
f32 CalcLabelLinesWidth(TextWriter* writer, const char* label, s32 first, s32 count, const char* text0,
                        const char* text1);
f32 CalcPageWidth(TextWriter* writer, const u16* text, s32 length, s32 page);
f32 PrintLabel(TextWriter* writer, const char* label);
f32 CalcCharWidth(TextWriter* writer, const char* label, s32 index, s32 value);
/** The width and height of the text with this label. */
math::Vec2 CalcTextSize(TextWriter* writer, const char* label);

}  // namespace msg
