// gfx::post::Dof, gfx::post::EventDof.
//
// Lambda numbers: main's constructor lambdas are $_0 (the constant buffer's fill, which left no
// code) and the depth-stencil states' $_1-$_2.

#include "gfx/post/dof.h"

#include <cstring>
#include <new>

#include <algorithm>

#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/post/bloom.h"
#include "gfx/util/state.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {
namespace post {

static_assert(offsetof(Dof, m_ParamBuffer) == 0x660, "");
static_assert(offsetof(Dof, m_StencilWrite) == 0x780, "");
static_assert(offsetof(Dof, m_NearStart) == 0x8b8, "");
static_assert(sizeof(Dof) == 0x8e0, "");
static_assert(sizeof(EventDof) == 0x8f0, "");

namespace {

// Not const: main keeps it in .data, so the optimiser can't treat it as constant memory and the copy
// below loads each 32-byte group before storing it. `used` stands in for whatever kept the original
// writable.
// FAKE: `used` on a plain table.
__attribute__((used)) nn::util::Float3 BOX_VERTICES[8] = {
    {-0.5f, 0.5f, -0.5f},  {-0.5f, 0.5f, 0.5f},  {0.5f, 0.5f, -0.5f},  {0.5f, 0.5f, 0.5f},
    {-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f},
};

// FAKE: Dof's parameter block, written through its own pointer. main stores m_OnlyFarOptimization
// through `this + 0x8b8` (the DAG keeps that base for an i8 store because an i64 store already uses
// it), and only when the flag's address exists before the float stores and the flag is written after
// them.
struct DofSettings {
    DofSettings() {
        bool& onlyFar = m_OnlyFarOptimization;
        m_NearStart = 0.0f;
        m_NearEnd = 10.0f;
        m_FarStart = 100.0f;
        m_FarEnd = 1000.0f;
        m_BlurSize = 4.0f;
        onlyFar = false;
    }
    f32 m_NearStart;
    f32 m_NearEnd;
    f32 m_FarStart;
    f32 m_FarEnd;
    f32 m_BlurSize;
    bool m_OnlyFarOptimization;
};

const u32 BOX_INDICES[36] = {
    0, 1, 2, 2, 1, 3, 1, 5, 3, 3, 5, 7, 3, 7, 2, 2, 7, 6,
    0, 4, 1, 1, 4, 5, 2, 6, 4, 2, 4, 0, 5, 4, 6, 5, 6, 7,
};

// Lets `setup` write both buffers of `buffer` (a template: the lambda is called directly).
template <class Setup>
void FillBuffers(UniformBuffer& buffer, Setup setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].m_Buffer.Unmap();
        buffer.m_Current ^= 1;
    }
}

// Creates `buffer` in `memory` and copies `data` into it. The copy has to sit inside the helper: the
// BufferInfo's lifetime then ends after the copy, which lets the copy's loads take the call's chain the
// way main's do.
void InitializeStaticBuffer(nn::gfx::Buffer* buffer, nn::gfx::Device* device, GpuMemory* memory, const void* data,
                            size_t size, s32 gpuAccessFlags) {
    nn::gfx::BufferInfo info = {};
    info.SetDefault();
    info.SetSize(size);
    info.SetGpuAccessFlags(gpuAccessFlags);
    size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
    ptrdiff_t offset = memory->allocate(alignment, size);
    buffer->Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
    std::memcpy(buffer->Map(), data, size);
    buffer->Unmap();
}

// The NVN state of the object's depth-stencil state.
// FAKE: reached by byte offset. main forms the address again in Dof::draw's last block instead of
// keeping the one it bound earlier; `&m_DepthStencil` is folded into that one.
NVNdepthStencilState* GetNvnState(ScreenSpaceObj* object) {
    return reinterpret_cast<NVNdepthStencilState*>(reinterpret_cast<u8*>(object) +
                                                   offsetof(ScreenSpaceObj, m_DepthStencil));
}

}  // namespace

// The CoC target, at the 1600x900 the scene is drawn at, and the scene's colour copy for the
// first blur.
DofBuffer::DofBuffer(Manager* manager) : m_Manager(manager), m_Blur1(nullptr) {
    ColorBuffer* coc = new ColorBuffer(m_Manager);
    m_Coc.reset(coc);
    TextureInitArg arg;
    arg.m_Width = 1600;
    arg.m_Height = 900;
    arg.m_Depth = 1;
    arg.m_ArrayLength = 1;
    arg.m_MemoryIndex = 2;
    arg.m_TileMode = 2;
    arg.m_Format = nn::gfx::ImageFormat_R16_G16_Float;
    arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer;
    arg.m_MultisampleCount = 1;
    coc->initialize(arg);
    coc->createTargets(arg.m_ArrayLength, arg.m_Format);
    m_Blur1 = m_Manager->findColorBuffer("full_r11g11b10");
}

// 0x7100912390
Dof::Dof(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(true, 1, 7, 7, nn::gfx::ComparisonFunction_Equal)),
      m_Camera(nullptr) {
    // main reads the manager once here for the sampler and the static buffers' device; the buffer
    // memory and the sampler's registration read it again, the mask rasterizer uses g_Manager's.
    new (&m_NearStart) DofSettings;
    Manager* owner = m_Manager;
    for (s32 i = 0; i < SHADER_COUNT; i++) {
        m_Shaders[i] = std::make_shared<Shader>("posteft", "dof");
        m_Shaders[i]->addOption("phase", i);
        m_Shaders[i]->addOption("res", 0);
        m_Shaders[i]->selectProgram();
    }
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, 0x20);
    FillBuffers(m_ParamBuffer, [](void* data, size_t size) { std::memset(data, 0, size); });
    // At function scope: main keeps its own stack slot (not shared with the later infos).
    nn::gfx::SamplerInfo samplerInfo = {};
    samplerInfo.SetDefault();
    m_Sampler.m_Sampler.Initialize(&owner->m_Device, samplerInfo);
    m_Sampler.m_Slot = m_Manager->registerSampler(&m_Sampler.m_Sampler);
    util::InitializeDepthStencilState(&m_StencilWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilRef(1);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Front);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_MaskRasterizer.Initialize(&g_Manager->m_Device, info);
    }
    m_VertexCount = 8;
    m_IndexCount = 36;
    InitializeStaticBuffer(&m_VertexBuffer, &owner->m_Device, memory, BOX_VERTICES, sizeof(BOX_VERTICES),
                           nn::gfx::GpuAccess_VertexBuffer);
    InitializeStaticBuffer(&m_IndexBuffer, &owner->m_Device, memory, BOX_INDICES, sizeof(BOX_INDICES),
                           nn::gfx::GpuAccess_IndexBuffer);
    m_VertexLayout.addAttribute(0, nn::gfx::AttributeFormat_32_32_32_Float);
    m_VertexLayout.initialize(0xc);
}

// Stays U: identical but for the register of the flushed buffer (x20 here, x19 in main), as
// Tonemap::calc.
// 0x7100912be4
void Dof::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_ParamBuffer.map<Params>();
    if (params != nullptr) {
        const cam::Projection* projection = m_Camera->m_Projection;
        f32 cameraNear = projection->m_Near;
        f32 cameraFar = projection->m_Far;
        params->m_NearStart = m_NearStart;
        params->m_NearScale = m_NearEnd;
        params->m_FarStart = m_FarStart;
        params->m_FarScale = m_FarEnd;
        params->m_NearScale = 1.0f / std::max(params->m_NearScale - params->m_NearStart, 0.1f);
        params->m_FarScale = 1.0f / std::max(params->m_FarScale - params->m_FarStart, 0.1f);
        params->m_CameraNear = cameraNear;
        params->m_CameraFar = cameraFar;
        params->m_BlurSize = m_BlurSize;
        params->m_FarDiagonal = m_FarStart * 1.4142f;
        m_ParamBuffer.unmap();
    }
}

void Dof::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_NearStart = 0.0f;
        m_NearEnd = 10.0f;
        m_FarStart = 100.0f;
        m_FarEnd = 1000.0f;
        m_BlurSize = 4.0f;
        m_OnlyFarOptimization = false;
    }
    archive.pushPrefix("dof");
    if (exchangeVisible(archive)) {
        archive.exchange("nearStart", &m_NearStart, m_NearStart);
        archive.exchange("nearEnd", &m_NearEnd, m_NearEnd);
        archive.exchange("farStart", &m_FarStart, m_FarStart);
        archive.exchange("farEnd", &m_FarEnd, m_FarEnd);
        archive.exchange("blurSize", &m_BlurSize, m_BlurSize);
        archive.exchange("onlyFarOptimization", &m_OnlyFarOptimization, m_OnlyFarOptimization);
    }
    archive.popPrefix();
}

// Has no parameters in the render parameter files: events set it.
void EventDof::exchangeParams(ParamArchive& archive) {}

// 0x71009135dc
bool Dof::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        const nn::util::Float2* size = static_cast<const nn::util::Float2*>(arg);
        s32 width = size->x;
        s32 height = size->y;
        m_Buffer->m_Coc->resize(width, height);
    }
    return event == 0;
}

// 0x71009138b8
bool EventDof::onEvent(s32 event, const void*) {
    if (event == 1) {
        m_HideFlags |= HIDE_BY_SCRIPT;
    }
    return event == 1;
}

// 0x71009138dc
void EventDof::draw(CommandBuffer& buffer) {
    if (m_IgnoresTranslucent) {
        return;
    }
    Dof::draw(buffer);
}

// 0x71009138ec
Dof::~Dof() {
    Manager* manager = m_Manager;
    nn::gfx::Device* first = &g_Manager->m_Device;
    m_StencilWrite.Finalize(first);
    m_NoDepth.Finalize(&g_Manager->m_Device);
    m_Sampler.m_Sampler.Finalize(&manager->m_Device);
    m_ParamBuffer.finalize();
    nn::gfx::Buffer* indexBuffer = &m_IndexBuffer;
    nn::gfx::Buffer* vertexBuffer = &m_VertexBuffer;
    indexBuffer->Finalize(&manager->m_Device);
    vertexBuffer->Finalize(&manager->m_Device);
    nn::gfx::VertexState* state = &m_VertexLayout.m_State;
    nn::gfx::Device* device = &g_Manager->m_Device;
    void* memory = state->GetMemory();
    state->Finalize(device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(memory);
    }
    m_MaskRasterizer.Finalize(&g_Manager->m_Device);
}

// 0x7100912d04
// Draws the depth of field: the coc target, two blurs by it and the write into the frame, and
// with the far-only optimization a box masks the stencil first so that only the far pixels are blurred.
void Dof::draw(CommandBuffer& buffer) {
    nn::gfx::DescriptorSlot sceneSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorSlot(0);
    nn::gfx::DescriptorSlot depthSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthSlot();
    nn::gfx::DescriptorSlot cocSlot = m_Buffer->m_Coc->getSlot();
    nn::gfx::DescriptorSlot blur1Slot = m_Buffer->m_Blur1->getSlot();
    nn::gfx::DescriptorSlot secondSlot = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getColorSlot(1);

    {
        s32 current = buffer.m_Current;
        ColorBuffer* target = m_Buffer->m_Coc.get();
        buffer.m_Buffers[current].ClearColor(target->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    {
        s32 current = buffer.m_Current;
        ColorBuffer* target = m_Buffer->m_Blur1;
        buffer.m_Buffers[current].ClearColor(target->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& commands = buffer.current();
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    m_ParamBuffer.bindVertexPixel(buffer, 4, 0x20);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    if (m_OnlyFarOptimization) {
        // Only the depth target: the box writes the stencil of the far pixels.
        std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
        m_Manager->setScreenViewport(buffer);
        m_Shaders[SHADER_MASK]->m_Program->Load(&buffer.current());
        buffer.current().SetDepthStencilState(&m_StencilWrite);
        buffer.current().SetRasterizerState(&m_MaskRasterizer);
        buffer.current().SetVertexState(&m_VertexLayout.m_State);
        {
            nn::gfx::GpuAddress vertices;
            m_VertexBuffer.GetGpuAddress(&vertices);
            s32 current = buffer.m_Current;
            size_t size = m_VertexCount * 0xc;
            buffer.m_Buffers[current].SetVertexBuffer(0, vertices, 0xc, size);
        }
        {
            nn::gfx::GpuAddress indices;
            m_IndexBuffer.GetGpuAddress(&indices);
            buffer.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList, nn::gfx::IndexFormat_Uint32,
                                         indices, m_IndexCount, 0);
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }

    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    if (!m_OnlyFarOptimization) {
        buffer.current().SetDepthStencilState(&m_NoDepth);
    }
    nn::gfx::DepthStencilView* depth;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        depth = frame->getDepthBuffer()->m_Targets.get();
    }

    // The CoC pass: the depth key and the coc into the coc target.
    {
        const nn::gfx::ColorTargetView* target = m_Buffer->m_Coc->m_Targets.get();
        buffer.current().SetRenderTargets(1, &target, depth);
    }
    m_Shaders[SHADER_COC]->m_Program->Load(&buffer.current());
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(2, nn::gfx::ShaderStage_Pixel, secondSlot, m_Sampler.m_Slot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    // The first blur: the scene into "full_r11g11b10", by the coc.
    {
        const nn::gfx::ColorTargetView* target = m_Buffer->m_Blur1->m_Targets.get();
        buffer.current().SetRenderTargets(1, &target, depth);
    }
    m_Shaders[SHADER_BLUR1]->m_Program->Load(&buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, sceneSlot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, cocSlot, m_Sampler.m_Slot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    // The second blur: the first blur's result into the frame buffer, by the coc.
    m_Manager->setFrameBufferView(buffer);
    m_Shaders[SHADER_BLUR2]->m_Program->Load(&buffer.current());
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, blur1Slot, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, cocSlot, m_Sampler.m_Slot);
    if (m_OnlyFarOptimization) {
        // The stencil operations of the NVN state are changed in place around the bind: the far pixels'
        // stencil is cleared while they are drawn.
        NVNdepthStencilState* state = GetNvnState(this);
        nvnDepthStencilStateSetStencilOp(state, NVN_FACE_FRONT, NVN_STENCIL_OP_ZERO, NVN_STENCIL_OP_ZERO,
                                         NVN_STENCIL_OP_ZERO);
        buffer.current().SetDepthStencilState(reinterpret_cast<nn::gfx::DepthStencilState*>(state));
        nvnDepthStencilStateSetStencilOp(state, NVN_FACE_FRONT, NVN_STENCIL_OP_KEEP, NVN_STENCIL_OP_KEEP,
                                         NVN_STENCIL_OP_KEEP);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// FAKE: not dof code. Bloom::draw's vertical blur pass, kept in another unit than its only caller so that it is
// inlined at the link (see bloom.cpp).
void BlurLevelVertical(Bloom& self, CommandBuffer& buffer, s64 level) {
    s32 current = buffer.m_Current;
    const nn::gfx::DescriptorSlot& textureSlot = self.m_BlurWorkTargets[level].m_TextureSlot;
    const nn::gfx::DescriptorSlot& samplerSlot = self.m_BlurWorkTargets[level].m_SamplerSlot;
    buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, textureSlot, samplerSlot);
    {
        current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        self.m_BlurBuffers[level][1].getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address,
                                                    sizeof(Bloom::BlurParams));
        buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address,
                                                    sizeof(Bloom::BlurParams));
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace post
}  // namespace gfx
