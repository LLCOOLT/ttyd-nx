#pragma once

// gfx::shapes::TextPane (RTTI; derived from gfx::ShapeObj): the pane of a layout that shows a
// text (constructor 0x7100274c30, destructors 0x71002753a8 and 0x7100275558). ui::UI creates it
// for a text locator of a model (0x71002e8468). The member names are invented
// (NAME_PROVENANCE.md); the SDK objects whose type is not traced are left as storage.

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

class TextPane : public ShapeObj {
public:
    // The quad the panes draw their characters with: one buffer in its own GPU memory, shared
    // by every pane (a function-local static of draw, destroyed by 0x71002767a0).
    struct QuadBuffer {
        QuadBuffer();   // inlined into draw
        ~QuadBuffer();

        GpuMemory* m_Memory;        // 0x00
        nn::gfx::Buffer m_Buffer;   // 0x08
    };

    // `charMax` characters at most; the vertex and index buffers take 0x120 bytes per character.
    TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax);
    ~TextPane() override;

    void update() override;                   // slot 3, 0x710027679c: nothing
    void draw(CommandBuffer& cmd) override;   // slot 4, 0x710027559c

    ui::UI* m_Locator;               // 0x30
    s32 m_CharMax;                   // 0x38
    std::unique_ptr<msg::TextWriter> m_Writer;  // 0x40: prints the pane's text
    // The SDK's display string buffer the writer fills (constructed by 0x71001b90d8, destroyed
    // by 0x71001b9184); its vertex work memory is the pointer at 0xe8.
    nn::font::DispStringBuffer m_DispString;  // 0x48
    u8 pad_80[0xe8 - 0x48 - sizeof(nn::font::DispStringBuffer)];
    void* m_DispStringWork;          // 0xe8
    u8 pad_f0[0x108 - 0xf0];
    GpuMemory* m_Pool;               // 0x108: "TextPanePool", when the shape's memory has no room
    u8 m_VertexStateMemory[0x48];    // 0x110
    nn::gfx::VertexState m_VertexState;  // 0x158
    nn::gfx::Sampler m_Sampler;      // 0x178
    s64 m_SamplerSlot;               // 0x1f0
    // The writer's character drawing parameters (0x38 bytes; its deleting destructor is the
    // third vtable slot).
    std::unique_ptr<msg::TagProcessor> m_DrawParam;  // 0x1f8
    // (A second copy of the class body declared the constructor as (shape, model, ui, s32
    // fontSize): ui::UI::createTextPane passes the font size as `charMax`. Merged.)
    bool m_Clip;  // 0x200: the text is cut to the pane while a message page scrolls in
    bool m_ClipSet;                  // 0x201
    u8 pad_202[0x210 - 0x202];
    nn::util::Vector3fType m_ClipMin;  // 0x210
    nn::util::Vector3fType m_ClipMax;  // 0x220
    UniformBuffer m_UniformBuffer;     // 0x230: vertex/index buffers in the shape's memory or TextPanePool
    nn::gfx::Sampler m_ShadowSampler;  // 0x2d0
    s64 m_ShadowSamplerSlot;         // 0x348
    // Constants of the pane's shader, set by the constructor.
    f32 m_ShaderParams[0x20];        // 0x350
    // Per-character work the message window clears when a page starts.
    f32 m_CharWork[0x60];  // 0x3d0
    union {
        // The text style is smaller than full width (UIStyleData::widthRate below 100;
        // msg::SetTextStyle 0x71002a2f38 writes it, the constructor clears it).
        bool m_NarrowStyle;  // 0x550
        // FIXME: an older name for the same byte; nothing reads it under this name.
        bool m_CharWorkValid;
    };
    s32 m_CharCount;  // 0x554
};
static_assert(sizeof(TextPane::QuadBuffer) == 0x50, "TextPane::QuadBuffer layout");
static_assert(offsetof(TextPane::QuadBuffer, m_Buffer) == 0x8, "TextPane::QuadBuffer layout");
// The constructor (0x7100274c30) clears both; msg::SetTextStyle (0x71002a2f38) writes the first.
static_assert(offsetof(TextPane, m_NarrowStyle) == 0x550, "TextPane layout");
static_assert(offsetof(TextPane, m_CharCount) == 0x554, "TextPane layout");

}  // namespace shapes
}  // namespace gfx
