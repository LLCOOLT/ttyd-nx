#pragma once

// gfx::shapes::TextPane (RTTI; derived from gfx::ShapeObj): the pane of a layout that shows a
// text (constructor 0x7100274c30, destructors 0x71002753a8 and 0x7100275558). ui::UI creates it
// for a text locator of a model (0x71002e8468). The member names are invented
// (NAME_PROVENANCE.md); the SDK objects whose type is not traced are left as storage.

#include <stddef.h>
#include <memory>

#include "gfx/handle.h"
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

// What the text pane hands its writer to draw characters with (0x38 bytes, constructed by the
// SDK's 0x71001bc3d4). Only the fields the constructor sets are mapped.
class PaneDrawParam {
public:
    PaneDrawParam();
    virtual void reserved();
    virtual ~PaneDrawParam();

    bool m_Enabled;        // 0x08
    u8 pad_09[0x14 - 0x09];
    // Cleared with one 8-byte store at 0x14 (TextPane ctor 0x7100274c30): two words.
    u32 m_Flags[2];        // 0x14
    u8 pad_1c[0x20 - 0x1c];
    void* m_Data[2];       // 0x20
    bool m_Visible;        // 0x30
    f32 m_Alpha;           // 0x34
};

// The handle base is gfx::ShapeObj's (its list node follows at 0x10).
class TextPane : public HandlePtr {
public:
    // The quad the panes draw their characters with: one buffer in its own GPU memory, shared
    // by every pane (a function-local static of draw, destroyed by 0x71002767a0).
    struct QuadBuffer {
        ~QuadBuffer();

        GpuMemory* m_Memory;        // 0x00
        nn::gfx::Buffer m_Buffer;   // 0x08
    };

    // `charMax` characters at most; the vertex and index buffers take 0x120 bytes per character.
    TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax);
    ~TextPane() override;

    virtual void update();                   // slot 3, 0x710027679c: nothing
    virtual void draw(CommandBuffer& cmd);   // slot 4, 0x710027559c

    u8 pad_10[0x20 - 0x10];          // the ShapeObj list node
    Shape* m_Shape;                  // 0x20: the shape of the model the pane is drawn on
    models::DefaultObj* m_Model;     // 0x28
    ui::UI* m_Locator;               // 0x30
    u32 m_CharMax;                   // 0x38
    msg::TextWriter* m_Writer;       // 0x40: prints the pane's text
    // The SDK's display string buffer the writer fills (constructed by 0x71001b90d8, destroyed
    // by 0x71001b9184); its vertex work memory is the pointer at 0xe8.
    u8 m_DispString[0xa0];           // 0x48
    void* m_DispStringWork;          // 0xe8
    u8 pad_f0[0x108 - 0xf0];
    GpuMemory* m_Pool;               // 0x108: "TextPanePool", when the shape's memory has no room
    u8 m_VertexStateMemory[0x48];    // 0x110
    nn::gfx::VertexState m_VertexState;  // 0x158
    nn::gfx::Sampler m_Sampler;      // 0x178
    s64 m_SamplerSlot;               // 0x1f0
    // The writer's character drawing parameters (0x38 bytes; its deleting destructor is the
    // third vtable slot).
    std::unique_ptr<PaneDrawParam> m_DrawParam;  // 0x1f8
    // (A second copy of the class body declared the constructor as (shape, model, ui, s32
    // fontSize): ui::UI::createTextPane passes the font size as `charMax`. Merged.)
    bool m_Clip;  // 0x200: the text is cut to the pane while a message page scrolls in
    bool m_ClipSet;                  // 0x201
    u8 pad_202[0x210 - 0x202];
    nn::util::Vector4fType m_ClipMin;  // 0x210
    nn::util::Vector4fType m_ClipMax;  // 0x220
    ptrdiff_t m_BufferOffset;        // 0x230: in the shape's memory
    size_t m_BufferSize;             // 0x238
    nn::gfx::Buffer m_VertexBuffer;  // 0x240
    nn::gfx::Buffer m_IndexBuffer;   // 0x288
    nn::gfx::Sampler m_ShadowSampler;  // 0x2d0
    s64 m_ShadowSamplerSlot;         // 0x348
    // Constants of the pane's shader, set by the constructor.
    f32 m_ShaderParams[0x20];        // 0x350
    // Per-character work the message window clears when a page starts.
    u8 m_CharWork[0x180];  // 0x3d0
    union {
        // The text style is smaller than full width (UIStyleData::widthRate below 100;
        // msg::SetTextStyle 0x71002a2f38 writes it, the constructor clears it).
        bool m_NarrowStyle;  // 0x550
        // FIXME: an older name for the same byte; nothing reads it under this name.
        bool m_CharWorkValid;
    };
    s32 m_CharCount;  // 0x554
};
// The constructor (0x7100274c30) clears both; msg::SetTextStyle (0x71002a2f38) writes the first.
static_assert(offsetof(TextPane, m_NarrowStyle) == 0x550, "TextPane layout");
static_assert(offsetof(TextPane, m_CharCount) == 0x554, "TextPane layout");

}  // namespace shapes
}  // namespace gfx
