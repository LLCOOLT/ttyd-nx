// gfx::OmniShadow and its shadow renderers (include/gfx/omni_shadow.h).

#include "gfx/omni_shadow.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

#include "fake.h"
#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "math/matrix.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

namespace {

// The collect types the renderers gather the scene's models for.
const CollectType COLLECT_POINT_SHADOW = static_cast<CollectType>(7);
const CollectType COLLECT_SPOT_SHADOW = static_cast<CollectType>(8);
// The model shader type and draw flags the depth is drawn with.
const s32 SHADOW_SHADER_TYPE = 5;
const u64 SHADOW_DRAW_FLAGS = 0x25;
// The Manager::m_UpdateFlags bit the spot renderer clears while it picks its elements.
const u64 UPDATE_FLAG_SPOT_PICKUP = 0x200;

// The near end the renderers take for a range: just before it, at most 0.99.
f32 NearOfRange(f32 range) {
    if (!(range >= 1.0f)) {
        return range - 0.01f;
    }
    return 0.99f;
}

// Layer `layer` of the first colour buffer of `frameBuffer` and of its depth buffer.
const nn::gfx::ColorTargetView* LayerColorTarget(const FrameBuffer& frameBuffer, s32 layer) {
    return &frameBuffer.m_Colors[0]->m_Targets[layer + 1];
}
// The depth target of one layer of the shadow map.
nn::gfx::DepthStencilView* LayerDepthTarget(const FrameBuffer& frameBuffer, s32 layer) {
    nn::gfx::DepthStencilView* target =
        frameBuffer.m_Depth ? &frameBuffer.m_Depth->m_Targets[layer + 1] : nullptr;
    if (frameBuffer.m_SharedDepth != nullptr) {
        target = &frameBuffer.m_SharedDepth->m_Targets[layer + 1];
    }
    return target;
}

// Writes `matrix`, the near end, the depth range and `layer` into a point face's constants.
void WriteShadowBlock(UniformBuffer& uniform, const nn::util::MatrixRowMajor4x3fType& matrix, const f32& nearZ,
                      const f32& farZ, const s32& layer) {
    PointLightShadowRenderer::ShadowBlock* block =
        static_cast<PointLightShadowRenderer::ShadowBlock*>(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map());
    if (block == nullptr) {
        return;
    }
    nn::util::MatrixStore(&block->m_ViewMatrix, matrix);
    block->m_Near = nearZ;
    block->m_InverseDepthRange = 1.0f / (farZ - nearZ);
    block->m_Layer = static_cast<f32>(layer);
    uniform.unmap();
}

// Writes a blur step on `layer`.
template <bool IsY>
void WriteBlurBlock(UniformBuffer& uniform, s32 size, const s32& layer) {
    PointLightShadowRenderer::BlurBlock* block =
        static_cast<PointLightShadowRenderer::BlurBlock*>(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map());
    if (block == nullptr) {
        return;
    }
    if (!IsY) {
        block->m_Step[0] = 1.0f / static_cast<f32>(size);
        block->m_Step[1] = 0.0f;
    } else {
        block->m_Step[0] = 0.0f;
        block->m_Step[1] = 1.0f / static_cast<f32>(size);
    }
    block->m_Layer = static_cast<f32>(layer);
    uniform.unmap();
}

// The buffer's current GPU address, returned by value.
nn::gfx::GpuAddress GpuAddressOf(const UniformBuffer& buffer) {
    nn::gfx::GpuAddress address;
    buffer.getGpuAddress(&address);
    return address;
}

// Binds `blur`'s constants to the pixel and geometry shaders (the buffer index read before the
// address, which is fetched for each) and draws the full-screen triangle.
void DrawBlurPass(CommandBuffer& buffer, const UniformBuffer& blur) {
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = GpuAddressOf(blur);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, blur.m_Size);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = GpuAddressOf(blur);
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Geometry, address, blur.m_Size);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x710038e1c4
// Blurs layer `layer` of `source`: across into `work`, then down back into the layer.
void BlurShadowMap(CommandBuffer& buffer, const UniformBuffer* blurs, s32 layer, FrameBuffer& source,
                   FrameBuffer& work, const util::Sampler& sampler) {
    work.clearColors(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    nn::gfx::DepthStencilView* workDepth = FrameBuffer::SelectDepthTarget(work.m_Depth.get(), work.m_SharedDepth);
    buffer.current().SetRenderTargets(work.m_ColorCount, work.m_ColorTargets, workDepth);
    {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot texture = source.m_Colors[0]->getSlot();
        const nn::gfx::DescriptorSlot& samplerSlot = sampler.m_Slot;
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, samplerSlot);
    }
    DrawBlurPass(buffer, blurs[0]);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);

    {
        nn::gfx::DepthStencilView* depth = LayerDepthTarget(source, layer);
        const nn::gfx::ColorTargetView* target = LayerColorTarget(source, layer);
        buffer.current().SetRenderTargets(1, &target, depth);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot texture = work.m_Colors[0]->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, sampler.m_Slot);
    }
    DrawBlurPass(buffer, blurs[1]);
}

// Clears layer `layer` of `target`'s depth and makes the layer the render target.
// The layer is read again after the clear.
inline void BeginLayer(CommandBuffer& buffer, FrameBuffer& target, const s32& layer) {
    nn::gfx::DepthStencilView* clear = LayerDepthTarget(target, layer);
    if (clear != nullptr) {
        buffer.current().ClearDepthStencil(clear, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
    nn::gfx::DepthStencilView* depth = LayerDepthTarget(target, layer);
    const nn::gfx::ColorTargetView* color = LayerColorTarget(target, layer);
    buffer.current().SetRenderTargets(1, &color, depth);
}

}  // namespace

// 0x710039248c
OmniShadowRendererBase::~OmniShadowRendererBase() = default;

// 0x7100392484
void OmniShadowRendererBase::deactivate() { m_IsActive = false; }

// 0x710038e350
PointLightShadowRenderer::PointLightShadowRenderer(Manager& manager) {
    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x200;
    arg.m_Name = "PointLightShadowRenderer";
    m_Elements.reset(new element::Manager(arg));

    GpuMemory* memory = manager.m_BufferMemory;
    for (UniformBuffer& shadow : m_Shadows) {
        shadow.initialize(memory, sizeof(ShadowBlock));
        shadow.clear<ShadowBlock>();
    }
    for (UniformBuffer& blur : m_FrontBlurs) {
        blur.initialize(memory, sizeof(BlurBlock));
        blur.clear<BlurBlock>();
    }
    for (UniformBuffer& blur : m_BackBlurs) {
        blur.initialize(memory, sizeof(BlurBlock));
        blur.clear<BlurBlock>();
    }
    // No light yet: the origin, no layers, a range of 1 and both faces looking down the axes.
    m_Near = NearOfRange(1.0f);
    m_Type = 0;
    m_Far = 1.0f;
    m_Position = nn::util::Vector4fType{};
    m_FaceLayers[0] = -1;
    m_FaceLayers[1] = -1;
    m_ViewMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    m_BackViewMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
}

// 0x710038eb88
PointLightShadowRenderer::~PointLightShadowRenderer() {
    for (UniformBuffer& shadow : m_Shadows) {
        shadow.finalize();
    }
    for (UniformBuffer& blur : m_FrontBlurs) {
        blur.finalize();
    }
    for (UniformBuffer& blur : m_BackBlurs) {
        blur.finalize();
    }
}

// Writes the constants of the two shadow maps of a point light, the front half and the back half, and of their blur.
// 0x710038edd8
void PointLightShadowRenderer::calc(s32 width, s32 height) {
    element::Manager* elements = m_Elements.get();
    elements->m_ViewMode = 1;
    // FAKE: the eye is assigned as a Vector3f (a plain 16-byte copy, high half first) rather than
    // through its float32x4_t.
    static_cast<nn::util::Vector3f&>(elements->m_Eye) = reinterpret_cast<const nn::util::Vector3f&>(m_Position);
    WriteShadowBlock(m_Shadows[0], m_ViewMatrix, m_Near, m_Far, m_FaceLayers[0]);
    WriteShadowBlock(m_Shadows[1], m_BackViewMatrix, m_Near, m_Far, m_FaceLayers[1]);
    WriteBlurBlock<false>(m_FrontBlurs[0], width, m_FaceLayers[0]);
    WriteBlurBlock<true>(m_FrontBlurs[1], height, m_FaceLayers[0]);
    WriteBlurBlock<false>(m_BackBlurs[0], width, m_FaceLayers[1]);
    WriteBlurBlock<true>(m_BackBlurs[1], height, m_FaceLayers[1]);
}

// 0x710038f104
void PointLightShadowRenderer::setLight(const ShadowLightInfo& info) {
    m_IsActive = true;
    m_Type = info.m_Type;
    m_Far = info.m_Range;
    m_Near = NearOfRange(info.m_Range);
    m_Position = info.m_Position;
    m_FaceLayers[0] = info.m_Layers[0];
    m_FaceLayers[1] = info.m_Layers[1];
    m_Layer = m_FaceLayers[0];
    m_ClipDistance = info.m_ClipDistance;
    float32x4_t dir = vld1q_f32(info.m_Direction);
    float32x4_t eye = m_Position._v;
    float32x4_t up = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    nn::util::neon::MatrixLookAtRightHanded(&m_ViewMatrix._m, eye, vaddq_f32(eye, dir), up);
    nn::util::neon::MatrixLookAtRightHanded(&m_BackViewMatrix._m, eye, vsubq_f32(eye, dir), up);
}

// Draws what is around the light into its two shadow maps. Returns the number of elements drawn into the back one.
// 0x710038f460
s32 PointLightShadowRenderer::draw(Manager& manager, Renderer& renderer, CommandBuffer& buffer, SceneObj* scene,
                                   FrameBuffer* target) {
    // What isVisible tests the elements against: a sphere around the light.
    float32x4_t position = m_Position._v;
    f32 far = m_Far;
    Renderer* cull = manager.m_Renderer;
    cull->m_CullSphere.center._v = position;
    cull->m_CullSphere.radius = far;
    scene->waitUpdateTask();
    util::Collect(scene->m_Models, m_Elements.get(), COLLECT_POINT_SHADOW, true);
    // 0x71003925b0: the elements at least the clip distance away.
    m_Elements->pickup(
        [this](const element::Element* element) { return m_ClipDistance * m_ClipDistance <= element->m_Depth; }, 0);

    // The front face, then the back face; the viewport is set once.
    nn::gfx::GpuAddress address;
    renderer.clearDrawCache();
    BeginLayer(buffer, *target, m_FaceLayers[0]);
    target->setViewport(buffer);
    m_Shadows[0].getGpuAddress(&address);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(ShadowBlock));
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Geometry, address, sizeof(ShadowBlock));
    m_Elements->drawPicked(buffer, SHADOW_SHADER_TYPE, SHADOW_DRAW_FLAGS);

    renderer.clearDrawCache();
    BeginLayer(buffer, *target, m_FaceLayers[1]);
    m_Shadows[1].getGpuAddress(&address);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(ShadowBlock));
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Geometry, address, sizeof(ShadowBlock));
    s32 drawn = m_Elements->drawPicked(buffer, SHADOW_SHADER_TYPE, SHADOW_DRAW_FLAGS);
    return drawn;
}

// Blurs both shadow maps of the light.
// 0x710038f890
void PointLightShadowRenderer::blur(CommandBuffer& buffer, FrameBuffer& source, FrameBuffer& work,
                                    const util::Sampler& sampler) {
    BlurShadowMap(buffer, m_FrontBlurs, m_FaceLayers[0], source, work, sampler);
    BlurShadowMap(buffer, m_BackBlurs, m_FaceLayers[1], source, work, sampler);
}

// 0x710038f900
SpotLightShadowRenderer::SpotLightShadowRenderer(Manager& manager) {
    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x200;
    arg.m_Name = "SpotLightShadowRenderer";
    m_Elements.reset(new element::Manager(arg));

    GpuMemory* memory = manager.m_BufferMemory;
    m_Shadow.initialize(memory, sizeof(ShadowBlock));
    m_Shadow.clear<ShadowBlock>();
    for (UniformBuffer& blur : m_Blurs) {
        blur.initialize(memory, sizeof(PointLightShadowRenderer::BlurBlock));
        blur.clear<PointLightShadowRenderer::BlurBlock>();
    }
    // No light yet: a range of 1 at the origin, looking down the axes with 45-degree cones.
    m_Type = 0;
    m_Near = NearOfRange(1.0f);
    m_Far = 1.0f;
    m_Position = nn::util::Vector4fType{};
    m_Angles[0] = 0.0f;
    m_Angles[1] = 0.0f;
    m_Cones[0] = 45.0f;
    m_Cones[1] = 45.0f;
    m_ViewMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
}

// 0x710038fdc8
SpotLightShadowRenderer::~SpotLightShadowRenderer() {
    m_Shadow.finalize();
    for (UniformBuffer& blur : m_Blurs) {
        blur.finalize();
    }
}

// 0x710038ff58
void SpotLightShadowRenderer::setLight(const ShadowLightInfo& info) {
    m_IsActive = true;
    m_Type = info.m_Type;
    m_Far = info.m_Range;
    m_Near = NearOfRange(info.m_Range);
    m_Position = info.m_Position;
    m_Layer = info.m_Layers[0];
    m_Cones[0] = info.m_Direction[2];
    m_Cones[1] = info.m_Direction[3];
    m_Angles[1] = info.m_Direction[1];
    m_Angles[0] = info.m_Direction[0];

    // The view from the light along its direction, the unit Y axis up.
    float32x4_t up = nn::util::Vector3f(nn::util::Vector3f::ConstantUnitY)._v;
    nn::util::Vector3fType direction = CalcLightDirection(m_Angles[0], m_Angles[1]);
    float32x4_t right = nn::util::neon::VectorCross(direction._v, up);
    up = nn::util::neon::VectorCross(right, direction._v);
    float32x4_t eye = m_Position._v;
    float32x4_t target = vaddq_f32(direction._v, eye);
    nn::util::neon::MatrixLookAtRightHanded(&m_ViewMatrix._m, eye, target, up);

    f32 depthRange = m_Far - m_Near;
    if (depthRange <= 0.1f) {
        depthRange = 0.1f;
    }
    m_Projection._v = vsetq_lane_f32(m_Near, m_Projection._v, 0);
    m_Projection._v = vsetq_lane_f32(1.0f / depthRange, m_Projection._v, 1);
    m_Projection._v = vsetq_lane_f32(1.0f / std::cos(nn::util::DegreeToRadian(90.0f - m_Cones[0] * 0.5f)), m_Projection._v, 2);
    m_Projection._v = vsetq_lane_f32(1.0f / std::cos(nn::util::DegreeToRadian(90.0f - m_Cones[1] * 0.5f)), m_Projection._v, 3);
}

// Writes the constants of the spot light's shadow map and of its blur.
// 0x71003902a4
void SpotLightShadowRenderer::calc(s32 width, s32 height) {
    ShadowBlock* block = m_Shadow.map<ShadowBlock>();
    if (block != nullptr) {
        nn::util::MatrixStore(&block->m_ViewMatrix, m_ViewMatrix);
        nn::util::VectorStore(&block->m_Projection, m_Projection);
        block->m_Layer = static_cast<f32>(m_Layer);
        m_Shadow.unmap();
    }
    WriteBlurBlock<false>(m_Blurs[0], width, m_Layer);
    WriteBlurBlock<true>(m_Blurs[1], height, m_Layer);
}

// Draws what the spot light sees into its shadow map, nearest first. Returns the number of elements drawn.
// 0x710039043c
s32 SpotLightShadowRenderer::draw(Manager& manager, Renderer& renderer, CommandBuffer& buffer, SceneObj* scene,
                                  FrameBuffer* target) {
    scene->waitUpdateTask();
    util::Collect(scene->m_Models, m_Elements.get(), COLLECT_SPOT_SHADOW, true);
    u64 flags = manager.m_UpdateFlags;
    manager.m_UpdateFlags = flags & ~UPDATE_FLAG_SPOT_PICKUP;
    // 0x71003926ac: nearest first.
    m_Elements->pickupAll(
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    renderer.clearDrawCache();
    BeginLayer(buffer, *target, m_Layer);
    target->setViewport(buffer);
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = GpuAddressOf(m_Shadow);
    buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, m_Shadow.m_Size);
    s32 drawn = m_Elements->drawPicked(buffer, SHADOW_SHADER_TYPE, SHADOW_DRAW_FLAGS);
    manager.m_UpdateFlags = (manager.m_UpdateFlags & ~UPDATE_FLAG_SPOT_PICKUP) | (flags & UPDATE_FLAG_SPOT_PICKUP);
    return drawn;
}

// Blurs the light's shadow map.
// 0x71003906b0
void SpotLightShadowRenderer::blur(CommandBuffer& buffer, FrameBuffer& source, FrameBuffer& work,
                                   const util::Sampler& sampler) {
    BlurShadowMap(buffer, m_Blurs, m_Layer, source, work, sampler);
}

// 0x7100391e74
void OmniShadowCasters::add(OmniShadowRendererBase* renderer, s32 mode) {
    auto push = [this, renderer](s32 kind, s32 index) {
        float32x4_t row0 = renderer->m_ViewMatrix._m.val[0];
        float32x4_t row1 = renderer->m_ViewMatrix._m.val[1];
        float32x4_t row2 = renderer->m_ViewMatrix._m.val[2];
        float32x4_t row3 = renderer->m_ViewMatrix._m.val[3];
        f32 near = renderer->m_Near;
        f32 far = renderer->m_Far;
        Entry& entry = m_Entries[m_Count++];
        entry.m_Renderer = renderer;
        entry.m_ViewMatrix._m.val[0] = row0;
        entry.m_ViewMatrix._m.val[1] = row1;
        entry.m_ViewMatrix._m.val[2] = row2;
        entry.m_ViewMatrix._m.val[3] = row3;
        entry.m_Near = near;
        entry.m_Far = far;
        entry.m_Kind = kind;
        entry.m_Index = index;
    };
    // Mode 1 takes both kinds (a spot one numbered from 1), mode 0 the point lights and any other mode the
    // spot lights. A switch with case 1 first gives main's block order and its shared return.
    switch (mode) {
    case 1:
        if (renderer->m_Type == LightInfo::TYPE_POINT) {
            push(0, m_PointCount);
            m_PointCount++;
        }
        if (renderer->m_Type == LightInfo::TYPE_SPOT) {
            push(1, m_SpotCount + 1);
            m_SpotCount++;
        }
        break;
    case 0:
        if (renderer->m_Type == LightInfo::TYPE_POINT) {
            push(0, m_PointCount);
            m_PointCount++;
        }
        break;
    default:
        if (renderer->m_Type == LightInfo::TYPE_SPOT) {
            push(1, m_SpotCount);
            m_SpotCount++;
        }
        break;
    }
}

namespace {

// util::InitializeRasterizerState with the setup called directly rather than through a
// std::function: main inlines the lambda and keeps no function object for it.
template <typename Setup>
inline void InitializeRasterizerState(nn::gfx::RasterizerState* state, Setup setup, Finalizer* finalizer) {
    nn::gfx::RasterizerStateInfo info = {};
    info.SetDefault();
    setup(info);
    state->Initialize(&g_Manager->m_Device, info);
    *finalizer += state;
}

}  // namespace

static_assert(offsetof(OmniShadow, m_Sampler) == 0x6a0, "");
static_assert(offsetof(OmniShadow, m_Casters) == 0x760, "");

// A frame buffer of `manager` (inlined into OmniShadow's constructor; the name is invented).
// FAKE: constructed in memory from mem::g_Manager->Alloc, the global operator new's body, instead of
// std::make_unique: the constructor's load of g_Manager is then visible before the link and moves above
// the stores into the frame buffer's description, as in main.
static inline std::unique_ptr<FrameBuffer> NewFrameBuffer(Manager* manager) {
    return std::unique_ptr<FrameBuffer>(new (mem::g_Manager->Alloc(sizeof(FrameBuffer), 0x10, 0)) FrameBuffer(manager));
}

// 0x71003906d0
OmniShadow::OmniShadow(Manager& manager)
    : RenderObj(manager), m_Renderer(m_Manager->m_Renderer), m_PointCount(0), m_SpotCount(0) {
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_BlendState, 0, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    util::InitializeDepthStencilState(&m_DepthWriteState, nullptr, &m_Finalizer);

    // The shadow map and the blur map.
    // Every field set: the format and mip count arrays are cleared, not the whole description.
    FrameBuffer::Info info;
    info.m_Width = 0x1c0;
    info.m_Height = 0x1c0;
    std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
    info.m_HasColor = true;
    info.m_HasDepth = true;
    info.m_ColorFormats[0] = static_cast<nn::gfx::ImageFormat>(0x1705);
    info.m_DepthFormat = static_cast<nn::gfx::ImageFormat>(0x1407);
    info.m_ColorCount = 1;
    std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
    info.m_ViewKind = 4;
    info.m_MipCounts[0] = 1;
    m_ShadowMap = NewFrameBuffer(m_Manager);
    m_ShadowMap->initialize(info, nullptr);
    std::fill(m_ShadowMap->m_ClearColor, m_ShadowMap->m_ClearColor + 4, 1.0f);
    info.m_ViewKind = 1;
    info.m_HasDepth = false;
    m_BlurMap = NewFrameBuffer(m_Manager);
    m_BlurMap->initialize(info, nullptr);
    std::fill(m_BlurMap->m_ClearColor, m_BlurMap->m_ClearColor + 4, 1.0f);

    m_BlurShader = std::make_shared<Shader>("filter", "blur_depth2_layer");
    m_BlurShader->addOption("kernel_type", 0)->selectProgram();

    util::InitializeDepthStencilState(
        &m_NoDepthState,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
        },
        &m_Finalizer);
    InitializeRasterizerState(
        &m_Rasterizer,
        [](nn::gfx::RasterizerStateInfo& info) {
            info.SetCullMode(nn::gfx::CullMode_Back);
            info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
            info.SetFillMode(nn::gfx::FillMode_Solid);
            info.SetDepthClipEnabled(false);
            info.SetScissorEnabled(true);
        },
        &m_Finalizer);

    for (Caster& caster : m_Picked) {
        caster = {-1, -1, -1, 0};
    }
    m_Casters.reset(new OmniShadowCasters());

    for (std::unique_ptr<PointLightShadowRenderer>& renderer : m_PointRenderers) {
        renderer = std::make_unique<PointLightShadowRenderer>(*m_Manager);
    }
    for (std::unique_ptr<SpotLightShadowRenderer>& renderer : m_SpotRenderers) {
        renderer = std::make_unique<SpotLightShadowRenderer>(*m_Manager);
    }
}

// 0x7100390e38
OmniShadow::~OmniShadow() {
    m_BlurMap->finalize();
    m_ShadowMap->finalize();
    m_Finalizer.finalize();
}

// 0x7100392238
bool OmniShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

// Whether a mix of `points` and `spots` lights fills `mode` (inlined into calc; the name is invented).
static inline bool IsMixComplete(s32 mode, s32 points, s32 spots) {
    switch (mode) {
    case 2:
        return spots == 2;
    case 0:
        return points == 2;
    case 1:
        return points == 1 && spots == 1;
    }
    return false;
}

// Takes every caster's renderer out of use and empties the entries (inlined into calc; the name is invented).
static inline void ResetCasters(OmniShadowCasters& casters) {
    for (OmniShadowCasters::Entry& entry : casters.m_Entries) {
        entry.m_Near = 0.99f;
        entry.m_Far = 1.0f;
        entry.m_Kind = -1;
        entry.m_ViewMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        entry.m_Index = -1;
        if (entry.m_Renderer != nullptr) {
            entry.m_Renderer->deactivate();
        }
        entry.m_Renderer = nullptr;
    }
    casters.m_Count = 0;
    casters.m_PointCount = 0;
    casters.m_SpotCount = 0;
}

// `row` with its last lane replaced by lane LANE of `half` (inlined into calc; the name is invented).
template <int LANE>
static inline float32x4_t ReplaceW(float32x4_t row, float32x2_t half) {
    return vcombine_f32(vget_low_f32(row), vset_lane_f32(vget_lane_f32(half, LANE), vget_high_f32(row), 1));
}

// The renderer constants of point light renderer `i` (inlined into calc; the name is invented).
static inline void StorePointConstants(const OmniShadow& shadow, Renderer& target, s32 i) {
    if (shadow.m_PointRenderers[i]->m_IsActive) {
        nn::util::MatrixStore(&target.m_OmniPoints.m_ViewMatrices[i], shadow.m_PointRenderers[i]->m_ViewMatrix);
        target.m_OmniPointDepth[i].m_Near = shadow.m_PointRenderers[i]->m_Near;
        target.m_OmniPointDepth[i].m_InverseDepthRange =
            1.0f / (shadow.m_PointRenderers[i]->m_Far - shadow.m_PointRenderers[i]->m_Near);
    }
}

// 0x71003911f4
void OmniShadow::calc() {
    m_PointCount = 0;
    m_SpotCount = 0;
    for (Caster& caster : m_Picked) {
        caster = {-1, -1, -1, 0};
    }
    Renderer* renderer = m_Manager->m_Renderer;
    std::vector<std::shared_ptr<LightGroup>>& groups = renderer->m_LightGroups;

    bool hasShadow;
    {
        std::vector<Candidate> candidates;
        if (renderer->m_DynamicShadowEnable) {
            // The visible shadow-casting lights, nearest first to the player or to the place the
            // renderer's cast mode names.
            for (size_t g = 0; g < groups.size(); g++) {
                LightGroup* group = groups[g].get();
                if (!group->m_IsEnabled) {
                    continue;
                }
                size_t count = group->m_Lights.size();
                for (size_t l = 0; l < count; l++) {
                    std::shared_ptr<LightInfo>& light = group->m_Lights[l];
                    light->m_BoneIndex = -1;  // FIXME: used here as the light's shadow slot
                    // Read before the tests: main's copy was moved down to the branch that uses it.
                    float32x4_t targetPos = m_Manager->m_Renderer->m_PlayerPosition._v;
                    if (!light->m_Visible || !(light->m_Intensity > 0.0f) || !(light->m_AnimIntensity > 0.0f) ||
                        !(light->m_IntensitySubMul > 0.0f) || !light->m_CastShadow) {
                        continue;
                    }
                    if (m_Manager->m_Renderer->m_LightCastShadowMode == 2) {
                        targetPos = m_Manager->m_Renderer->m_LightCastShadowPos._v;
                    }
                    float32x4_t offset = vsubq_f32(targetPos, light->m_Position._v);
                    // FAKE: two empty barriers. They lengthen the live ranges of this loop by two
                    // instructions, so the register allocator takes them before `lights` below, as main's did.
                    FAKE_BARRIER();
                    FAKE_BARRIER();
                    candidates.push_back({static_cast<s32>(g), static_cast<s32>(l),
                                          nn::util::neon::VectorLengthSquared(offset)});
                }
            }
            // 0x71003929e0 (std::__sort of $_4)
            std::sort(candidates.begin(), candidates.end(),
                      [](const Candidate& a, const Candidate& b) { return a.m_DistanceSq < b.m_DistanceSq; });

            // At most one point and one spot light, or two of a kind.
            s32 slot = 0;
            for (const Candidate& candidate : candidates) {
                const std::shared_ptr<LightInfo>& light = groups[candidate.m_Group]->m_Lights[candidate.m_Light];
                s32 type = light->m_Type;
                s32 points = m_PointCount;
                s32 spots = m_SpotCount;
                if (type == LightInfo::TYPE_SPOT) {
                    spots++;
                }
                if (type == LightInfo::TYPE_POINT) {
                    points++;
                }
                s32 mode;
                if (spots == 1 && points > 0 && points < 2) {
                    mode = 1;
                } else if (spots > 0) {
                    mode = 2;
                } else if (points > 0) {
                    mode = 0;
                } else if (points == 0 && spots == 0) {
                    mode = 3;
                } else {
                    continue;
                }
                m_Mode = mode;
                m_Picked[slot] = {candidate.m_Group, candidate.m_Light, slot, light->m_Type};
                slot++;
                m_PointCount = points;
                m_SpotCount = spots;
                if (IsMixComplete(m_Mode, points, spots)) {
                    break;
                }
            }
            // 0x7100393a30 (std::__sort of $_5)
            std::sort(std::begin(m_Picked), std::end(m_Picked),
                      [](const Caster& a, const Caster& b) { return a.m_Type < b.m_Type; });

            s32 picked = 0;
            for (const Caster& caster : m_Picked) {
                if (caster.m_Group != -1) {
                    groups[caster.m_Group]->m_Lights[caster.m_Light]->m_BoneIndex = picked++;  // FIXME: as above
                }
            }
            hasShadow = picked > 0;
        } else {
            // Without dynamic shadows no light keeps a shadow slot.
            for (std::shared_ptr<LightGroup>& groupPtr : groups) {
                LightGroup* group = groupPtr.get();
                if (group->m_IsEnabled) {
                    size_t count = group->m_Lights.size();
                    for (size_t i = 0; i < count; i++) {
                        group->m_Lights[i]->m_BoneIndex = -1;  // FIXME: as above
                    }
                }
            }
            hasShadow = false;
        }
    }
    m_HasShadow = hasShadow;
    if (!hasShadow) {
        return;
    }

    ResetCasters(*m_Casters);

    // Each picked light sets up a renderer of its type, taken in order.
    Renderer* lights = m_Manager->m_Renderer;
    s32 n = 0;
    ShadowLightInfo info;
    for (const Caster& caster : m_Picked) {
        if (caster.m_Group == -1) {
            continue;
        }
        const LightInfo* light = lights->m_LightGroups[caster.m_Group]->m_Lights[caster.m_Light].get();
        // The light's range, scaled and clamped to `maxRange` with m_RadiusScale.
        auto setRange = [&](f32 maxRange) {
            info.m_Type = light->m_Type;
            f32 range = light->m_OuterRadius;
            if (light->m_RadiusScale) {
                range = std::min(std::max(range * light->m_RadiusScaleFactor, 0.02f), maxRange);
            }
            info.m_Range = range;
            info.m_Near = range >= 1.0f ? 0.99f : range - 0.01f;
            std::memcpy(&info.m_Position, &light->m_Position, sizeof(info.m_Position));
        };
        if (light->m_Type == LightInfo::TYPE_POINT) {
            setRange(200.0f);
            info.m_ClipDistance = m_ClipDistance;
            info.m_Layers[0] = n * 2;
            info.m_Layers[1] = n * 2 + 1;
            // The first face looks along the camera's direction with m_OffsetsOmniCameraDir,
            // else along Z.
            math::Vec3 dir;
            if (m_OffsetsOmniCameraDir) {
                dir._v = m_Camera->m_View->getDir()._v;
            } else {
                dir._v = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f, 0.0f);
            }
            dir.Normalize();
            std::memcpy(info.m_Direction, &dir, sizeof(info.m_Direction));
            m_PointRenderers[n]->setLight(info);
            m_Casters->add(m_PointRenderers[n].get(), m_Mode);
        } else if (light->m_Type == LightInfo::TYPE_SPOT) {
            setRange(1000.0f);
            info.m_Direction[1] = light->m_Altitude;
            info.m_Direction[0] = light->m_Azimuth;
            info.m_Direction[2] = light->m_OuterConeAngle;
            info.m_Direction[3] = light->m_OuterConeAngle;
            info.m_Layers[0] = m_Mode == 1 ? n + 1 : n;
            m_SpotRenderers[n]->setLight(info);
            m_Casters->add(m_SpotRenderers[n].get(), m_Mode);
        } else {
            continue;
        }
        n++;
    }

    OmniShadowCasters* casters = m_Casters.get();
    for (OmniShadowCasters::Entry& entry : casters->m_Entries) {
        if (entry.m_Kind != -1) {
            entry.m_Renderer->calc(m_ShadowMap->m_Width, m_ShadowMap->m_Height);
        }
    }
    // The renderer's constants.
    Renderer* target = m_Renderer;
    StorePointConstants(*this, *target, 0);
    StorePointConstants(*this, *target, 1);
    for (s32 i = 0; i < 2; i++) {
        const SpotLightShadowRenderer* spot = m_SpotRenderers[i].get();
        if (spot->m_IsActive) {
            nn::util::MatrixRowMajor4x4fType mat;
            float32x4_t row0 = spot->m_ViewMatrix._m.val[0];
            float32x4_t row1 = spot->m_ViewMatrix._m.val[1];
            float32x4_t row2 = spot->m_ViewMatrix._m.val[2];
            float32x4_t row3 = spot->m_ViewMatrix._m.val[3];
            float32x4_t projection = spot->m_Projection._v;
            mat._m.val[0] = ReplaceW<0>(row0, vget_low_f32(projection));
            mat._m.val[1] = ReplaceW<1>(row1, vget_low_f32(projection));
            mat._m.val[2] = ReplaceW<0>(row2, vget_high_f32(projection));
            mat._m.val[3] = ReplaceW<1>(row3, vget_high_f32(projection));
            nn::util::MatrixStore(&target->m_OmniSpotViewProj[i], mat);
        }
    }
    s32 kindCount = 0;
    for (const OmniShadowCasters::Entry& entry : casters->m_Entries) {
        if (entry.m_Kind != -1) {
            target->m_OmniShadowKinds[kindCount++] = static_cast<f32>(entry.m_Renderer->m_Layer);
        }
    }
    target->m_DropShadowAmount = 1.0f - m_SpotLightShadowDarkness * 0.01f;
}

// 0x7100391fd8
void OmniShadow::draw(CommandBuffer& buffer) {
    if (!m_HasShadow) {
        return;
    }
    m_ShadowMap->clearColors(buffer);
    buffer.current().SetBlendState(&m_BlendState);
    buffer.current().SetDepthStencilState(&m_DepthWriteState);
    OmniShadowCasters* casters = m_Casters.get();
    for (OmniShadowCasters::Entry& entry : casters->m_Entries) {
        if (entry.m_Kind != -1) {
            entry.m_Renderer->draw(*m_Manager, *m_Renderer, buffer, m_Scene, m_ShadowMap.get());
        }
    }
    buffer.current().SetRasterizerState(&m_Rasterizer);
    buffer.current().SetDepthStencilState(&m_NoDepthState);
    nn::g3d::ResShaderProgram* program = m_BlurShader->m_Program;
    program->Load(&buffer.current());
    for (OmniShadowCasters::Entry& entry : casters->m_Entries) {
        if (entry.m_Kind != -1) {
            entry.m_Renderer->blur(buffer, *m_ShadowMap, *m_BlurMap, m_Sampler);
        }
    }
    // The shadow map for the lit passes, at slot 23 of the pixel and compute stages.
    nn::gfx::DescriptorSlot shadowMap = m_ShadowMap->m_Colors[0]->getSlot();
    buffer.current().SetTextureAndSampler(0x17, nn::gfx::ShaderStage_Pixel, shadowMap, m_Sampler.m_Slot);
    buffer.current().SetTextureAndSampler(0x17, nn::gfx::ShaderStage_Compute, shadowMap, m_Sampler.m_Slot);
}

// Takes no events.
// 0x7100392230
bool OmniShadow::onEvent(s32 event, const void* arg) { return false; }

// 0x7100392300
void OmniShadow::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("omni_shadow");
    archive.exchange("spotLightShdowDarkness", &m_SpotLightShadowDarkness, m_SpotLightShadowDarkness);
    archive.exchange("omniShadowBias", &m_OmniShadowBias, m_OmniShadowBias);
    archive.exchange("clipDistance", &m_ClipDistance, m_ClipDistance);
    archive.exchange("offsetOmniCameraDir", &m_OffsetsOmniCameraDir, m_OffsetsOmniCameraDir);
    archive.popPrefix();
}

// The defaults of a light. Out of line in a unit that never makes a light: main's link inlines it
// into std::make_shared<LightInfo> (0x7100347da4) and LightGroup::createPointLight/createSpotLight
// only after their own units are optimised, which leaves the m_Type zero store where main has it.
// Its real file is not known (no out-of-line copy survives); this unit stands in for it.
LightInfo::LightInfo()
    : m_Type(0), m_Direction{nn::util::neon::VectorSet(0.0f, -1.0f, 0.0f, 0.0f)},
      m_Color{nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f)}, m_Position{nn::util::neon::VectorZero()},
      m_OuterConeAngle(80.0f), m_InnerConeAngle(20.0f), m_OuterRadius(5.0f), m_InnerRadius(1.0f),
      m_Visible(true), m_Azimuth(0.0f), m_Altitude(90.0f), m_AnimIntensity(1.0f), m_IntensitySubMul(1.0f),
      m_Intensity(1.0f), m_ShaderParams{1.0f, 1.0f}, m_RadiusScale(false), m_RadiusScaleFactor(1.0f),
      m_Matrix(nn::util::MatrixRowMajor4x3f::ConstantIdentity), m_BoneIndex(-1), m_UsesMatrix(0),
      m_Param5Tenths(0), m_CastShadow(false), m_DefaultCastShadow(false), m_ScaleWithoutProbes(false),
      m_ModelControlled(true), pad_d0(false), m_Animated(true), m_ScalesWithProbes(true), m_ApplyBackSurface(true),
      m_BackFlag(false), m_DiffuseOff(false), m_ParamD6(0), m_ParamD8(0), m_Name() {}

}  // namespace gfx
