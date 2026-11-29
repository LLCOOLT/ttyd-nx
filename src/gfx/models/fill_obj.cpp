// gfx::models::FillObj.

#include "gfx/models/fill_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"

namespace gfx {
namespace models {

// 0x7100271ccc
FillObj::~FillObj() {
    m_VertexState.Finalize(&g_Manager->m_Device);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (nn::gfx::Buffer& buffer : m_ConstantBuffers) {
        if (buffer.IsInitialized()) {
            buffer.Finalize(device);
        }
    }
    m_IndexBuffer.Finalize(device);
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
    nn::gfx::CommandBuffer& commands = buffer.current();
    commands.SetVertexState(&m_VertexState);
    m_Shader->load(buffer.current());
    // The full-screen quad as a strip, each vertex in the fill colour.
    struct Vertex {
        f32 m_Pos[3];
        nn::util::Color4f m_Color;
    };
    static const f32 kCorners[4][2] = {{-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}};
    m_ConstantBufferIndex ^= 1;
    Vertex* vertices = static_cast<Vertex*>(m_ConstantBuffers[m_ConstantBufferIndex].Map());
    for (s32 i = 0; i < 4; i++) {
        vertices[i].m_Pos[0] = kCorners[i][0];
        vertices[i].m_Pos[1] = kCorners[i][1];
        vertices[i].m_Pos[2] = 0.0f;
        vertices[i].m_Color = m_Color;
    }
    m_ConstantBuffers[m_ConstantBufferIndex].FlushMappedRange(0, sizeof(Vertex) * 4);
    m_ConstantBuffers[m_ConstantBufferIndex].Unmap();
    nn::gfx::GpuAddress address;
    m_ConstantBuffers[m_ConstantBufferIndex].GetGpuAddress(&address);
    buffer.current().SetVertexBuffer(0, address, sizeof(Vertex), sizeof(Vertex) * 4);
    m_IndexBuffer.GetGpuAddress(&address);
    buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleStrip, nn::gfx::IndexFormat_Uint32, address, 4, 0);
}

}  // namespace models
}  // namespace gfx
