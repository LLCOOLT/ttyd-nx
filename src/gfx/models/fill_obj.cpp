// gfx::models::FillObj: a model object that fills the screen with one colour, drawn with the "final"
// archive's "fill" shader from a GPU memory of its own ("Pool_FillObj").

#include "gfx/models/fill_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"

namespace gfx {
namespace models {

FillObj::~FillObj() {
    Manager* manager = g_Manager;
    m_VertexState.m_State.Finalize(&manager->m_Device);
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_ConstantBuffer.finalize();
    m_IndexBuffer.Finalize(device);
    manager = g_Manager;
    m_RasterizerState.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_DepthStencilState.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_BlendState.m_State.Finalize(&manager->m_Device);
    m_Memory->destroy();
}

/** Adds the fill to `manager` as a single element. Returns true. */
bool FillObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<FillObj*>(this)->draw(buffer);
    };
    element::ElementArg arg;
    arg.m_Name = m_Name;
    arg.m_CollectType = element::COLLECT_LAYER;
    arg.m_BlendType = element::BLEND_TYPE_TRANSLUCENT;
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

/** Makes the blend and depth states: the colour is mixed over the picture by its alpha. */
inline void FillObj::initializeStates() {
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
        nn::gfx::Device* device = &g_Manager->m_Device;
        m_BlendState.m_State.SetMemory(m_BlendState.m_Memory, nn::gfx::BlendState::GetRequiredMemorySize(info));
        m_BlendState.m_State.Initialize(device, info);
    }
    {
        nn::gfx::DepthStencilStateInfo info = {};
        info.SetDefault();
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        m_DepthStencilState.Initialize(&g_Manager->m_Device, info);
    }
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetScissorEnabled(false);
        info.SetDepthClipEnabled(true);
        m_RasterizerState.Initialize(device, info);
    }

    nn::gfx::Device* device = &g_Manager->m_Device;
    m_ConstantBuffer.initialize(m_Memory, 0x70, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::BufferInfo info = {};
        info.SetDefault();
        GpuMemory* memory = m_Memory;
        info.SetSize(0x10);
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(device, info);
        ptrdiff_t offset = memory->allocate(align, 0x10);
        m_IndexBuffer.Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
        static const u32 INDICES[4] = {0, 1, 2, 3};
        memcpy(m_IndexBuffer.Map(), INDICES, sizeof(INDICES));
        m_IndexBuffer.Unmap();
    }
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
        nn::gfx::VertexStateInfo info = {};
        info.SetDefault();
        nn::gfx::VertexAttributeStateInfo attributes[2] = {};
        attributes[0].SetDefault();
        attributes[0].SetShaderSlot(0);
        attributes[0].SetBufferIndex(0);
        attributes[0].SetFormat(nn::gfx::AttributeFormat_32_32_32_Float);
        attributes[0].SetOffset(0);
        attributes[1].SetDefault();
        attributes[1].SetOffset(0x0c);
        attributes[1].SetShaderSlot(1);
        attributes[1].SetBufferIndex(0);
        attributes[1].SetFormat(nn::gfx::AttributeFormat_32_32_32_32_Float);
        nn::gfx::VertexBufferStateInfo buffer = {};
        buffer.SetDefault();
        buffer.SetStride(0x1c);
        info.SetVertexAttributeStateInfoArray(attributes, 2);
        info.SetVertexBufferStateInfoArray(&buffer, 1);
        m_VertexState.m_State.SetMemory(m_VertexState.m_Memory, nn::gfx::VertexState::GetRequiredMemorySize(info));
        m_VertexState.m_State.Initialize(device, info, nullptr);
    }
}

FillObj::FillObj(Manager* manager, SceneObj* scene, const char* const& name)
    : ModelObj(*manager, scene, reinterpret_cast<const ModelObj::InitArg&>(name)), m_ConstantBuffer(), reserved_7c0(0) {
    m_Color = nn::util::Color4f::ConstantBlack;

    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_FillObj";
    memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
    memoryArg.m_Size = 0x1000;
    Manager* gfxManager = g_Manager;
    GpuMemory* memory = new GpuMemory(gfxManager, memoryArg);
    gfxManager->addGpuMemory(memory);
    m_Memory = memory;
    initializeStates();

    m_Shader = std::make_shared<Shader>("final", "fill");
    m_Shader->selectProgram();
}

/** Draws the full-screen quad in the fill colour. */
void FillObj::draw(CommandBuffer& buffer) {
    buffer.current().SetVertexState(&m_VertexState.m_State);
    auto* program = m_Shader->m_Program;
    program->Load(&buffer.current());
    // The full-screen quad as a strip, each vertex in the fill colour.
    struct Vertex {
        f32 m_Pos[3];
        f32 m_Color[4];
    };
    static const Vertex VERTICES[4] = {
        {{-1.0f, 1.0f, 0.0f}, {}},
        {{-1.0f, -1.0f, 0.0f}, {}},
        {{1.0f, 1.0f, 0.0f}, {}},
        {{1.0f, -1.0f, 0.0f}, {}},
    };
    Vertex* vertices = m_ConstantBuffer.map<Vertex>();
    memcpy(vertices, VERTICES, sizeof(VERTICES));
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
