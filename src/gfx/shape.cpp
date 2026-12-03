// gfx::Shape: the draw settings of one shape of a model.

#include "gfx/shape.h"

#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/models/default_obj.h"
#include "mem/manager.h"

namespace gfx {

// 0x7100273484
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers (the draft is
// small enough to be inlined until the constructor is written in full).
__attribute__((noinline)) Shape::Shape(models::DefaultObj* model, const CreateArg& arg)
    : m_Model(model), m_Res(arg.m_Res), m_ShapeObj(arg.m_ShapeObj), m_Material(arg.m_Material) {
    m_VertexBufferCount = 1;
    // TODO: the vertex state and its 0x3b0 bytes of buffer state, the vertex attributes and
    // buffers of the shape's resource matched to the material's shader, the change-IBL textures
    // of the material's user data (DefaultObj::setChangeIbl), the render category, special mask
    // and depth settings read from the material's render infos.
}

// 0x7100274904
Shape::~Shape() {
    while (!m_Drawers.empty()) {
        ShapeDrawer& drawer = m_Drawers.front();
        m_Drawers.erase(drawer);
        delete &drawer;
    }
    void* memory = m_VertexState.GetMemory();
    m_VertexState.Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(3)->Free(memory);
    }
}

namespace models {

// 0x71002749b8
ShapeDraw::~ShapeDraw() {}

// 0x7100274b44
void ShapeDraw::initializeParams(MemoryPoolSet* memory) {
    m_Params.reset(new ShapeParams());
    m_ParamBuffer.initialize(memory, 0x20);
    m_ParamBuffer.clear<ShapeParamBlock>();
}

// 0x7100274a3c
void ShapeDraw::initializeQuery(MemoryPoolSet* memory) {
    if (m_CountsSamples) {
        return;
    }
    // Query buffers: 16 bytes each, GPU-written (access flags 0x802).
    m_VisibleSamples.initialize(memory, 0x10, 0x802);
    m_VisibleSamples.clear<SampleCountBlock>();
    m_HiddenSamples.initialize(memory, 0x10, 0x802);
    m_HiddenSamples.clear<SampleCountBlock>();
    m_CountsSamples = true;
}

}  // namespace models

}  // namespace gfx
