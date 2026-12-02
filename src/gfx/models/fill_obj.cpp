// gfx::models::FillObj.

#include "gfx/models/fill_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"

namespace gfx {
namespace models {

// 0x7100271ccc
FillObj::~FillObj() {
    m_VertexState.Finalize(&g_Manager->m_Device);
    m_ConstantBuffer.finalize();
    m_IndexBuffer.Finalize(&g_Manager->m_Device);
    m_RasterizerState.Finalize(&g_Manager->m_Device);
    m_DepthStencilState.Finalize(&g_Manager->m_Device);
    m_BlendState.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

// 0x7100272080
bool FillObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<FillObj*>(this)->draw(buffer);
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

// 0x7100271618
FillObj::FillObj(Manager* manager, SceneObj* scene, const char* const& name)
    : ModelObj(manager, scene, name != nullptr ? name : "<noname>") {
    // TODO: the GPU memory "Pool_FillObj", the "final" archive's "fill" shader, the vertex state
    // (position and colour, stride 0x1c), the blend, depth and rasterizer states, the two
    // constant buffers of 0x70 bytes and the index buffer of the quad.
}

// 0x7100271eb8
void FillObj::draw(CommandBuffer& buffer) {
    buffer.current().SetVertexState(&m_VertexState);
    Shader* shader = m_Shader.get();
    shader->load(buffer.current());
    // The full-screen quad as a strip, each vertex in the fill colour.
    struct Vertex {
        f32 m_Pos[3];
        f32 m_Color[4];
    };
    static const Vertex kVertices[4] = {
        {{-1.0f, 1.0f, 0.0f}, {}},
        {{-1.0f, -1.0f, 0.0f}, {}},
        {{1.0f, 1.0f, 0.0f}, {}},
        {{1.0f, -1.0f, 0.0f}, {}},
    };
    Vertex* vertices = m_ConstantBuffer.map<Vertex>();
    memcpy(vertices, kVertices, sizeof(kVertices));
    for (s32 i = 0; i < 4; i++) {
        vertices[i].m_Color[0] = m_Color.v[0];
        vertices[i].m_Color[1] = m_Color.v[1];
        vertices[i].m_Color[2] = m_Color.v[2];
        vertices[i].m_Color[3] = m_Color.v[3];
    }
    m_ConstantBuffer.m_Buffers[m_ConstantBuffer.m_Current].FlushMappedRange(0, m_ConstantBuffer.m_Size);
    m_ConstantBuffer.m_Buffers[m_ConstantBuffer.m_Current].Unmap();
    {
        nn::gfx::GpuAddress address;
        m_ConstantBuffer.getGpuAddress(&address);
        buffer.current().SetVertexBuffer(0, address, sizeof(Vertex), sizeof(Vertex) * 4);
    }
    {
        nn::gfx::GpuAddress address;
        m_IndexBuffer.GetGpuAddress(&address);
        buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleStrip, nn::gfx::IndexFormat_Uint32, address, 4, 0);
    }
}

}  // namespace models
}  // namespace gfx
