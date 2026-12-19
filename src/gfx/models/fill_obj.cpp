// gfx::models::FillObj.

#include "gfx/models/fill_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"

namespace gfx {
namespace models {

// 0x7100271ccc
FillObj::~FillObj() {
    Manager* manager = g_Manager;
    m_VertexState.Finalize(&manager->m_Device);
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_ConstantBuffer.finalize();
    m_IndexBuffer.Finalize(device);
    manager = g_Manager;
    m_RasterizerState.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_DepthStencilState.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_BlendState.Finalize(&manager->m_Device);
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
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

// 0x7100271618
FillObj::FillObj(Manager* manager, SceneObj* scene, const char* const& name)
    : ModelObj(manager, scene, name), m_ConstantBuffer() {
    m_Color = nn::util::Color4f::ConstantBlack;
    m_Unk7c0 = 0;
    m_Shader = nullptr;

    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_FillObj";
    memoryArg.m_PoolProperty = 0x22;
    memoryArg.m_Size = 0x1000;
    m_Memory = new GpuMemory(m_Manager, memoryArg);
    m_Manager->addGpuMemory(m_Memory);

    {
        nn::gfx::BlendStateInfo info = {};
        info.SetDefault();
        nn::gfx::BlendTargetStateInfo target = {};
        target.SetDefault();
        target.SetChannelMask(nn::gfx::ChannelMask_Red | nn::gfx::ChannelMask_Green | nn::gfx::ChannelMask_Blue);
        target.SetBlendEnabled(true);
        target.SetColorBlendFunction(nn::gfx::BlendFunction_Add);
        target.SetSourceColorBlendFactor(nn::gfx::BlendFactor_SourceAlpha);
        target.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_OneMinusSourceAlpha);
        info.SetBlendTargetStateInfoArray(&target, 1);
        m_BlendState.SetMemory(m_BlendStateMemory, nn::gfx::BlendState::GetRequiredMemorySize(info));
        m_BlendState.Initialize(&g_Manager->m_Device, info);
    }
    {
        nn::gfx::DepthStencilStateInfo info = {};
        info.SetDefault();
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        m_DepthStencilState.Initialize(&g_Manager->m_Device, info);
    }
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetScissorEnabled(true);
        info.SetDepthClipEnabled(false);
        m_RasterizerState.Initialize(&g_Manager->m_Device, info);
    }

    m_ConstantBuffer.initialize(m_Memory, 0x70, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::BufferInfo info = {};
        info.SetDefault();
        info.SetSize(0x10);
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, info);
        ptrdiff_t offset = (m_Memory->m_Offset + align - 1) & ~(align - 1);
        m_Memory->m_Offset = offset + 0x10;
        m_IndexBuffer.Initialize(&g_Manager->m_Device, info, &m_Memory->m_Pool, offset, 0x10);
        u32* indices = static_cast<u32*>(m_IndexBuffer.Map());
        indices[0] = 0;
        indices[1] = 1;
        indices[2] = 2;
        indices[3] = 3;
        m_IndexBuffer.Unmap();
    }
    {
        nn::gfx::VertexStateInfo info = {};
        info.SetDefault();
        nn::gfx::VertexAttributeStateInfo attributes[2] = {};
        attributes[0].SetDefault();
        attributes[0].SetShaderSlot(0);
        attributes[0].SetBufferIndex(0);
        attributes[0].SetFormat(nn::gfx::AttributeFormat_32_32_32_Float);
        attributes[0].SetOffset(0);
        attributes[1].SetDefault();
        attributes[1].SetShaderSlot(1);
        attributes[1].SetBufferIndex(0);
        attributes[1].SetFormat(nn::gfx::AttributeFormat_32_32_32_32_Float);
        attributes[1].SetOffset(0x0c);
        nn::gfx::VertexBufferStateInfo buffer = {};
        buffer.SetDefault();
        buffer.SetStride(0x1c);
        info.SetVertexAttributeStateInfoArray(attributes, 2);
        info.SetVertexBufferStateInfoArray(&buffer, 1);
        m_VertexState.SetMemory(m_VertexStateMemory, nn::gfx::VertexState::GetRequiredMemorySize(info));
        m_VertexState.Initialize(&g_Manager->m_Device, info, nullptr);
    }

    m_Shader = std::make_shared<Shader>("final", "fill");
    m_Shader->selectProgram();
}

// 0x7100271eb8
void FillObj::draw(CommandBuffer& buffer) {
    buffer.current().SetVertexState(&m_VertexState);
    auto* program = m_Shader->m_Program;
    program->Load(&buffer.current());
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
    m_ConstantBuffer.m_Buffers[m_ConstantBuffer.m_Current].m_Buffer.FlushMappedRange(0, m_ConstantBuffer.m_Size);
    m_ConstantBuffer.m_Buffers[m_ConstantBuffer.m_Current].m_Buffer.Unmap();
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
