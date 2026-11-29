// gfx::shapes::TextPane: the shape that draws the text of a layout's text pane.

#include "gfx/shapes/text_pane.h"

#include <cstring>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "msg/text_writer.h"
#include "ui/ui.h"

namespace gfx {
namespace shapes {

namespace {

// Each character takes 0x120 bytes of vertices and as many of indices.
const size_t CHAR_BUFFER_SIZE = 0x120;

// The constants the constructor stores into m_ShaderParams (0x350 ... 0x3d0): sixteen 2D
// directions of about unit length (a sampling pattern).
const f32 SHADER_PARAMS[0x20] = {
    -0.204906f, -0.314239f, 0.622509f,  0.874008f,  -0.632071f, 0.684859f,  -0.452685f, -0.911474f,
    -0.197121f, -0.067316f, 0.958105f,  -0.985369f, 0.420201f,  -0.682914f, 0.246397f,  0.485023f,
    -0.782744f, 0.918651f,  -0.88661f,  0.834292f,  0.181486f,  0.882374f,  0.614207f,  -0.999501f,
    -0.988523f, 0.059364f,  0.763762f,  0.49934f,   -0.301624f, 0.233806f,  -0.241339f, -0.632147f,
};

}  // namespace

// 0x7100274c30
TextPane::TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax)
    : m_Shape(shape), m_Model(model), m_Locator(locator), m_CharMax(charMax) {
    m_Writer = new msg::TextWriter();
    m_Pool = nullptr;
    m_SamplerSlot = -1;
    m_DrawParam.reset(new PaneDrawParam());
    m_Clip = false;
    m_ClipSet = false;
    // TODO: the rest of the constructor (0x7100274d04 onward):
    //  - m_ClipMin and m_ClipMax from nn::util's zero vector, the buffers zeroed, m_VertexBuffer
    //    and m_IndexBuffer constructed, m_ShadowSampler constructed, m_ShadowSamplerSlot = -1;
    //  - the display string buffer for m_CharMax characters: its work memory from the memory
    //    manager (heap 3) through the SDK's size query (0x71001b9198), then its Initialize
    //    (0x71001b9114) on the graphics device;
    //  - m_Sampler with the default SamplerInfo and filter 0x202 / address 0x2a, registered
    //    through gfx::Manager::registerSampler into m_SamplerSlot; m_ShadowSampler with filter 0
    //    into m_ShadowSamplerSlot;
    //  - the two buffers of m_CharMax * CHAR_BUFFER_SIZE bytes: from the shape's memory (the
    //    pool at Shape+0x690, 0x710024fb1c) when it has room, else from a new "TextPanePool"
    //    GpuMemory (heap 0x22, m_CharMax * 0x240 bytes) kept in m_Pool;
    //  - the vertex state: six attributes (position, colours, texture coordinates; offsets 0,
    //    0xc, 0x1c, 0x2c, 0x38, 0x40), stride 0x48, its memory in m_VertexStateMemory;
    //  - the writer's back pointers (pane, display string), its scale (1, -1), the draw
    //    parameter and the font from gfx::Manager+0x148, flags 0x111;
    //  - m_ShaderParams from SHADER_PARAMS, m_CharWork cleared, m_CharCount = 0.
    std::memcpy(m_ShaderParams, SHADER_PARAMS, sizeof(m_ShaderParams));
    std::memset(m_CharWork, 0, sizeof(m_CharWork));
    m_CharCount = 0;
}

// 0x71002753a8 (the deleting destructor 0x7100275558 frees the pane after it)
TextPane::~TextPane() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_VertexState.Finalize(device);
    if (m_VertexBuffer.IsInitialized()) {
        m_VertexBuffer.Finalize(device);
    }
    if (m_IndexBuffer.IsInitialized()) {
        m_IndexBuffer.Finalize(device);
    }
    if (m_Pool != nullptr) {
        m_Pool->destroy();
    }
    m_Sampler.Finalize(device);
    m_ShadowSampler.Finalize(device);
    if (m_DispStringWork != nullptr) {
        operator delete(m_DispStringWork);
    }
    // TODO: the display string buffer's destructor (0x71001b9184) runs here, before the
    // members' own destructors.
    delete m_Writer;
    m_Writer = nullptr;
}

// 0x710027679c
void TextPane::update() {}

// 0x710027559c
void TextPane::draw(CommandBuffer& cmd) {
    // TODO (4.5 KB, not written): builds the character quads of the writer's display string
    // into m_VertexBuffer (four vertices of 0x48 bytes per character: position, the colours of
    // the text's colour tags from msg::Manager's project (LMS_GetColorByLabel), and texture
    // coordinates, rotated by the per-character angles of m_CharWork with sinf/cosf), flushes
    // it, and records the draw: the quad buffer (a QuadBuffer static created on first use, in
    // its own GpuMemory), the vertex state, the samplers' descriptor slots and the scissor
    // from m_ClipMin/m_ClipMax when m_Clip is set, into the command buffer of the current
    // thread (cmd + 0x48 + index * 0xe0).
    (void)cmd;
}

// The destructor of draw's static quad buffer (0x71002767a0 is its unique_ptr's).
TextPane::QuadBuffer::~QuadBuffer() {
    m_Buffer.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

}  // namespace shapes
}  // namespace gfx
