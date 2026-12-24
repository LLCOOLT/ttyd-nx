// gfx::post::Dof, the depth of field pass, and gfx::post::EventDof, the one the events drive. The parameters
// are named after the property set "dof".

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

// FAKE: `used` and not const, which keeps the table in writable data.
__attribute__((used)) nn::util::Float3 BOX_VERTICES[8] = {
    {-0.5f, 0.5f, -0.5f},
    {-0.5f, 0.5f, 0.5f},
    {0.5f, 0.5f, -0.5f},
    {0.5f, 0.5f, 0.5f},
    {-0.5f, -0.5f, -0.5f},
    {-0.5f, -0.5f, 0.5f},
    {0.5f, -0.5f, -0.5f},
    {0.5f, -0.5f, 0.5f},
};

// FAKE: Dof's parameters as a block, written through a pointer of its own.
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
    0,
    1,
    2,
    2,
    1,
    3,
    1,
    5,
    3,
    3,
    5,
    7,
    3,
    7,
    2,
    2,
    7,
    6,
    0,
    4,
    1,
    1,
    4,
    5,
    2,
    6,
    4,
    2,
    4,
    0,
    5,
    4,
    6,
    5,
    6,
    7,
};

/** Lets `setup` write both buffers of `buffer` (a template: the lambda is called directly). */
template <class Setup>
void FillBuffers(UniformBuffer& buffer, Setup setup) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        setup(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map(), buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].m_Buffer.Unmap();
        buffer.m_Current ^= 1;
    }
}

/** Creates `buffer` in `memory` and copies `data` into it. */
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

/** The NVN state of the object's depth-stencil state. */
// FAKE: reached by its offset in bytes, so that the address is computed again at each use.
NVNdepthStencilState* GetNvnState(ScreenSpaceObj* object) {
    return reinterpret_cast<NVNdepthStencilState*>(reinterpret_cast<u8*>(object) +
                                                   offsetof(ScreenSpaceObj, m_DepthStencil));
}

}  // namespace

/**
 * Makes the target for the circle of confusion (CoC: how far a pixel is out of focus), at the 1600x900 the
 * scene is drawn at, and the scene's colour copy for the first blur.
 */
DofBuffer::DofBuffer(Manager* manager) : m_Manager(manager), m_Blur1(nullptr) {
    ColorBuffer* coc = new ColorBuffer(m_Manager);
    m_Coc.reset(coc);
    TextureInitArg arg;
    arg.m_Width = 1600;
    arg.m_Height = 900;
    arg.m_Depth = 1;
    arg.m_ArrayLength = 1;
    arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
    arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
    arg.m_Format = nn::gfx::ImageFormat_R16_G16_Float;
    arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer;
    arg.m_MultisampleCount = 1;
    coc->initialize(arg);
    coc->createTargets(arg.m_ArrayLength, arg.m_Format);
    m_Blur1 = m_Manager->findColorBuffer("full_r11g11b10");
}

Dof::Dof(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(true, 1, 7, 7, nn::gfx::ComparisonFunction_Equal)),
      m_Camera(nullptr) {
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

/** Writes the constant buffer. */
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

/** Exchanges the "dof" parameters with `archive`. */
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

/** Has no parameters in the render parameter files: events set it. */
void EventDof::exchangeParams(ParamArchive& archive) {}

/** EVENT_RESIZE resizes the blur buffer. */
bool Dof::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESIZE) {
        const nn::util::Float2* size = static_cast<const nn::util::Float2*>(arg);
        s32 width = size->x;
        s32 height = size->y;
        m_Buffer->m_Coc->resize(width, height);
    }
    return event == Renderer::EVENT_RESIZE;
}

/** EVENT_RESET_SCRIPT_SETTINGS hides the object as the scripts' Disable does. */
bool EventDof::onEvent(s32 event, const void*) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        m_HideFlags |= HIDE_BY_SCRIPT;
    }
    return event == Renderer::EVENT_RESET_SCRIPT_SETTINGS;
}

/** Draws unless the translucent models are to be left sharp. */
void EventDof::draw(CommandBuffer& buffer) {
    if (m_IgnoresTranslucent) {
        return;
    }
    Dof::draw(buffer);
}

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

/**
 * Draws the depth of field: the coc target, two blurs by it and the write into the frame, and with the
 * far-only optimization a box masks the stencil first so that only the far pixels are blurred.
 */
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

/** Sets the textures and constants of the bloom's vertical blur of mip `level`. */
// FAKE: an invented function of Bloom::draw (src/gfx/post/bloom.cpp), in this file so that it is only inlined
// at the link.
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
