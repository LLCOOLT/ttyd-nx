#pragma once

// gfx::shapes::TextPane (RTTI; derived from gfx::ShapeObj): the shape that draws the text of a layout's text
// pane. ui::UI makes one for a text locator of a model.

#include <stddef.h>
#include <memory>

#include "gfx/handle.h"
#include "gfx/shape.h"
#include "gfx/uniform_buffer.h"
#include "msg/text_writer.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace msg {
class TextWriter;
}

namespace ui {
class UI;
}

namespace gfx {

class CommandBuffer;
class Shape;
struct GpuMemory;

namespace models {
class DefaultObj;
}

namespace shapes {

/** The text of a text pane: a msg::TextWriter lays the characters out, draw turns them into rectangles. */
class TextPane : public ShapeObj {
public:
    /**
     * The quad the panes draw their characters with: one buffer in its own GPU memory, shared by every pane.
     */
    struct QuadBuffer {
        /** Fills the buffer with the indices of 0x1000 quads, two triangles each. */
        QuadBuffer();
        /** Releases the buffer and its memory. */
        ~QuadBuffer();

        GpuMemory* m_Memory;        // 0x00
        nn::gfx::Buffer m_Buffer;   // 0x08
    };

    /** Draws at most `charMax` characters, in the place of `locator`. */
    TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax);
    ~TextPane() override;

    /** Does nothing. */
    void update() override;
    /** Draws the text, one rectangle for each character, cut to the pane while m_Clip is set. */
    void draw(CommandBuffer& cmd) override;

    ui::UI* m_Locator;               // 0x30
    s32 m_CharMax;                   // 0x38
    std::unique_ptr<msg::TextWriter> m_Writer;  // 0x40: prints the pane's text
    // The SDK's display string buffer, which the writer fills.
    nn::font::DispStringBuffer m_DispString;  // 0x48
    u8 pad_80[0xe4 - 0x48 - sizeof(nn::font::DispStringBuffer)];
    s32 m_DispCharCount;             // 0xe4: the characters in m_DispStringWork
    void* m_DispStringWork;          // 0xe8
    u8 pad_f0[0x108 - 0xf0];
    GpuMemory* m_Pool;               // 0x108: "TextPanePool", when the shape's memory has no room
    u8 m_VertexStateMemory[0x48];    // 0x110
    nn::gfx::VertexState m_VertexState;  // 0x158
    nn::gfx::Sampler m_Sampler;      // 0x178
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x1f0
    // What the writer handles the tags of the text with (color, size, waits).
    std::unique_ptr<msg::TagProcessor> m_DrawParam;  // 0x1f8
    bool m_Clip;  // 0x200: the text is cut to the pane while a message page scrolls in
    bool m_ClipSet;                  // 0x201
    u8 pad_202[0x210 - 0x202];
    nn::util::Vector3fType m_ClipMin;  // 0x210
    nn::util::Vector3fType m_ClipMax;  // 0x220
    UniformBuffer m_Vertices;          // 0x230: the characters' vertices, for two frames
    nn::gfx::Sampler m_ShadowSampler;  // 0x2d0
    nn::gfx::DescriptorSlot m_ShadowSamplerSlot;  // 0x348
    // Offsets from -1 to 1 in no order, by which waving and shaking characters are moved.
    f32 m_Jitter[0x20];              // 0x350
    // The scale of the first 96 characters that pop in: from 3 towards 1. 0 for a character not drawn yet; the
    // message window clears them when a page starts.
    f32 m_CharScales[0x60];  // 0x3d0
    // The text style is smaller than full width (UIStyleData::widthRate below 100, from
    // msg::SetTextStyle).
    bool m_NarrowStyle;  // 0x550
    s32 m_FrameCount;  // 0x554: the frames the text has been shown, for its animations
};
static_assert(sizeof(TextPane::QuadBuffer) == 0x50, "TextPane::QuadBuffer layout");
static_assert(offsetof(TextPane::QuadBuffer, m_Buffer) == 0x8, "TextPane::QuadBuffer layout");
// The constructor clears both; msg::SetTextStyle writes the first.
static_assert(offsetof(TextPane, m_NarrowStyle) == 0x550, "TextPane layout");
static_assert(offsetof(TextPane, m_FrameCount) == 0x554, "TextPane layout");

}  // namespace shapes
}  // namespace gfx
