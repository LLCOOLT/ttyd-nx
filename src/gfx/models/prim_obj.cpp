// gfx::models::PrimObj and gfx::models::PrimMaskObj.

#include "gfx/models/prim_obj.h"

#include "gfx/command_buffer.h"
#include "gfx/element.h"
#include "gfx/manager.h"

namespace gfx {
namespace models {

static_assert(offsetof(PrimObj, m_VertexBuffer) == 0x640, "");
static_assert(offsetof(PrimObj, m_Vertices) == 0x780, "");
static_assert(offsetof(PrimObj, m_Mask) == 0x7c8, "");
static_assert(offsetof(PrimMaskObj, m_Owner) == 0x700, "");

PrimObj::~PrimObj() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_VertexState.Finalize(&g_Manager->m_Device);
    m_VertexBuffer.finalize();
    m_Memory->destroy();
    m_Sampler.Finalize(device);
}

bool PrimObj::destroy() {
    if (m_Mask != nullptr) {
        m_Mask->destroy();
    }
    return ModelObj::destroy();
}

// Not matching yet: the zeroing of the argument differs (main clears 0x14-0x38 in one run); the
// function stays U.
bool PrimObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<PrimObj*>(this)->draw(buffer);
    };
    element::ElementArg arg;
    arg.m_Name = m_Name;
    arg.m_CollectType = 2;
    arg.m_SubType = 2;
    arg.m_Pass = 2;
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

PrimMaskObj::~PrimMaskObj() {
    m_VertexBuffer.finalize();
    m_VertexState.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

void PrimMaskObj::calcWorld() {
    if (m_Owner->m_MaskTriangles.empty()) {
        return;
    }
    nn::util::Float3* out = m_VertexBuffer.map<nn::util::Float3>();
    if (out == nullptr) {
        return;
    }
    for (const PrimObj::Triangle& triangle : m_Owner->m_MaskTriangles) {
        nn::util::VectorStore(&out[0], triangle.m_Positions[0]);
        nn::util::VectorStore(&out[1], triangle.m_Positions[1]);
        nn::util::VectorStore(&out[2], triangle.m_Positions[2]);
        out += 3;
    }
    m_VertexBuffer.unmap();
}

// Not matching yet, as PrimObj::collect.
bool PrimMaskObj::collect(element::Manager& manager, CollectType type) const {
    if (type == 9) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            const_cast<PrimMaskObj*>(this)->draw(buffer);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = 1;
        arg.m_SubType = 0;
        arg.m_Pass = 0;
        arg.m_Group = 1;
        arg.m_ShaderType = 13;
        arg.m_Depth = 0.0f;
        manager.add(std::move(draw), arg);
    }
    return true;
}

}  // namespace models
}  // namespace gfx
