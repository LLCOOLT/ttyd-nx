// gfx::OverWriteColor.
//
// Lambda numbers (main's, from its typeinfo names): the element filters and compares are made at parse
// time through element::MakeFilter/MakeCompare: _drawCore $_0-$_1, _drawCoreExBlend $_2-$_3 and two more
// ($_4-$_5, PickupHidden below, FAKE). Then the std::function lambdas in function order: the constructor
// $_6-$_11 (so it is defined first), then _drawCoreExBlend's decal filter $_12.

#include "nn/util/util_VectorApi.h"
#include <string>

#include "gfx/camera.h"
#include "gfx/decal_renderer.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/script_targets.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(OverWriteColor, m_Scene) == 0x630, "");
static_assert(offsetof(OverWriteColor, m_UniformBuffer) == 0x648, "");
static_assert(offsetof(OverWriteColor, m_BlendExShaders) == 0x708, "");
static_assert(offsetof(OverWriteColor, m_DecalBlend) == 0x788, "");
static_assert(offsetof(OverWriteColor, m_LinearSampler) == 0x860, "");

namespace {

// The arguments as main builds them for a stencil-tested filter: cleared as a whole, then set.
ScreenSpaceObj::InitArg MakeStencilInitArg(s32 mode, bool test, u8 ref, u8 readMask, u8 writeMask, bool clears) {
    ScreenSpaceObj::InitArg arg = {};
    arg.m_BlendMode = mode;
    arg.m_Stencil.m_StencilTest = test;
    arg.m_Stencil.m_StencilRef = ref;
    arg.m_Stencil.m_StencilReadMask = readMask;
    arg.m_Stencil.m_StencilWriteMask = writeMask;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Equal;
    arg.m_Stencil.m_ClearsStencil = clears;
    return arg;
}

}  // namespace

// 0x71009ea934
OverWriteColor::OverWriteColor(Manager& manager)
    : ScreenSpaceObj(manager, MakeStencilInitArg(3, true, 0, 7, 7, true)),
      m_Scene(nullptr),
      m_Camera(nullptr),
      m_LdrBuffer(nullptr),
      m_CaptureBuffer(nullptr),
      m_EnablesBlendEX(false),
      m_EnablesBlendTexture(false),
      m_IsFillMode(false) {
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_CaptureBuffer = m_Manager->findColorBuffer("full_r10g10b10a2");
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.clear<Params>();
    for (s32 mode = 0; mode < 2; mode++) {
        m_BlendExShaders[mode] = std::make_shared<Shader>("filter", "overwrite_color_blend_ex");
        m_BlendExShaders[mode]->addOption("mode", mode);
        m_BlendExShaders[mode]->selectProgram();
    }

    util::InitializeBlendState(&m_DecalBlend, 0, 1, 0xf, false, &m_Finalizer);
    util::InitializeBlendState(&m_ExBlend, 7, 3, 0xf, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int target) {
                                   if (target == 0) {
                                       info.SetChannelMask(7);
                                   }
                               });
    util::InitializeBlendState(&m_ExBlendOpaque, 7, 3, 0xf, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int target) {
                                   if (target == 0) {
                                       info.SetColorBlendFunction(nn::gfx::BlendFunction_Add);
                                       info.SetSourceColorBlendFactor(nn::gfx::BlendFactor_One);
                                       info.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_Zero);
                                       info.SetChannelMask(7);
                                   }
                               });
    util::InitializeBlendState(&m_CoreBlend, 6, 3, 0xf, true, &m_Finalizer,
                               [](nn::gfx::BlendTargetStateInfo& info, int target) {
                                   if (target == 1) {
                                       info.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_OneMinusSourceAlpha);
                                       info.SetColorBlendFunction(nn::gfx::BlendFunction_Add);
                                       info.SetBlendEnabled(true);
                                       info.SetSourceColorBlendFactor(nn::gfx::BlendFactor_SourceAlpha);
                                       info.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_Zero);
                                       info.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_One);
                                       info.SetAlphaBlendFunction(nn::gfx::BlendFunction_Add);
                                       info.SetChannelMask(0xc);
                                   }
                               });
    util::InitializeDepthStencilState(
        &m_StencilWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
}

// 0x71009eb8ec
void OverWriteColor::_drawCore(CommandBuffer& buffer, bool afterReflection) {
    auto* mgr = m_Scene->m_ElementManager.get();
    s32 collectType = afterReflection ? 0x100 : 1;
    s32 count = mgr->pickup(
        element::MakeFilter([collectType](const element::Element* e) {
            // The owner of an over-written element is its blend type.
            return e->m_ShaderType == 0x28 && e->m_CollectType == collectType &&
                   *static_cast<const OverWriteColorComponent::BlendType*>(e->m_Owner.m_Object) ==
                       OverWriteColorComponent::BLEND_TYPE_SHADER_18;
        }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; }));
    if (count == 0) {
        return;
    }
    // FIXME: the command buffer function of GOT entry 0x7100f0afe8, read as the NVN barrier.
    nvnCommandBufferBarrier(buffer.currentNvn(), 0x12);
    m_Manager->m_Renderer->clearDrawCache();
    {
        std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
        gbuffer->setRenderTargets(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    buffer.current().SetDepthStencilState(&m_DepthEqual);
    buffer.current().SetBlendState(&m_CoreBlend);
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x18);
    nvnCommandBufferBarrier(buffer.currentNvn(), 0x12);
}

// Inlined into draw.
void OverWriteColor::_drawCoreExBlend(CommandBuffer& buffer, bool afterReflection) {
    s32 collectType = afterReflection ? 0x100 : 1;
    element::List list;
    s32 count = m_Scene->m_ElementManager->pickup(
        &list,
        element::MakeFilter([collectType](const element::Element* e) {
            const OverWriteColorComponent::BlendType* blendType =
                e->m_Owner.get<OverWriteColorComponent::BlendType>();
            bool noOwner = blendType == nullptr;
            bool drawn;
            if (!noOwner) {
                bool inBlend = static_cast<u32>(*blendType - 1) < 2;
                bool inCollect = e->m_CollectType == collectType;
                drawn = e->m_ShaderType == 0x28 && inCollect && inBlend;
            }
            return !noOwner && drawn;
        }),
        element::MakeCompare(
            [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; }));
    if (count == 0) {
        return;
    }
    {
        // Main reads the target before the buffer index.
        auto* target = &m_LdrBuffer->m_Targets[0];
        buffer.current().ClearColor(target, 1.0f, 1.0f, 1.0f, 0.0f, nullptr);
    }
    if (!m_IsFillMode && m_EnablesBlendTexture) {
        DecalRenderer* decal = dynamic_cast<DecalRenderer*>(m_Manager->m_Renderer->findObj("DeferredDecal"));
        // FAKE: the decal renderer always exists here; marks the cast result non-null so that its
        // null test goes (main has none) while the hide test stays after the filter's construction.
        __builtin_assume(decal != nullptr);
        // The decals whose kinds include "owc_mask".
        decal->drawOverriddenIfShown(buffer, static_cast<DecalRenderer::DrawPass>(7), m_LdrBuffer, &m_DecalBlend, [](const DecalRenderer::LocalData& data) {
            for (std::string kind : data.m_Kinds) {
                if (kind == "owc_mask") {
                    return true;
                }
            }
            return false;
        });
    }
    {
        std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
        gbuffer->setRenderTarget(buffer, 0);
    }
    m_Manager->setScreenViewport(buffer);
    buffer.current().SetDepthStencilState(&m_DepthEqual);
    buffer.current().SetBlendState(&m_ExBlend);
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_UniformBuffer.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
        buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    }
    {
        nn::gfx::DescriptorSlot texture = m_LdrBuffer->getSlot();
        buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, texture, m_LinearSampler.m_Slot);
    }
    list.draw(buffer, 0, 5, 0x19);
}

// 0x71009eb0a4
OverWriteColor::~OverWriteColor() {
    m_Finalizer.finalize();
    m_UniformBuffer.finalize();
}

// 0x71009eb314
void OverWriteColor::calc() {
    ScreenSpaceObj::calc();
    Params* params = m_UniformBuffer.map<Params>();
    nn::util::Vector3fType direction = CalcLightDirection(m_Settings.m_Azimuth, m_Settings.m_Altitude);
    nn::util::Vector3fType position;
    position._v = vaddq_f32(m_Settings.m_Position._v, m_Settings.m_SeedOffset._v);
    f32 blendWidth = m_Settings.m_BlendWidth;
    nn::util::VectorStore(&params->m_Position, position);
    params->m_BlendWidth = blendWidth;
    f32 blendPower = m_Settings.m_BlendPower;
    nn::util::VectorStore(&params->m_Direction, direction);
    params->m_BlendPower = blendPower;
    f32 waveFrequency = m_Settings.m_WaveFrequency;
    f32 waveAmplitude = m_Settings.m_WaveAmplitude;
    f32 waveSpeed = m_Settings.m_WaveSpeed;
    f32 positionOffset = m_Settings.m_PositionOffset;
    params->m_WaveFrequency = waveFrequency;
    params->m_WaveAmplitude = waveAmplitude;
    params->m_WaveSpeed = waveSpeed;
    params->m_PositionOffset = positionOffset;
    f32 axisZBlend = m_Settings.m_EnablesAxisZBlend ? 1.0f : 0.0f;
    f32 fillMode = m_IsFillMode ? 1.0f : 0.0f;
    params->m_Reserved[0] = 0;
    params->m_Reserved[1] = 0;
    params->m_AxisZBlend = axisZBlend;
    params->m_FillMode = fillMode;
    m_UniformBuffer.unmap();
}

// FAKE: main numbers two more parse-time element lambdas ($_4-$_5, a filter and a compare) here, in a
// function that LTO dropped; what it is is unknown. Nothing calls this (docs/FAKES.md).
[[maybe_unused]] static s32 PickupHidden(element::Manager* elements, element::List* list) {
    return elements->pickup(
        list, element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x28; }),
        element::MakeCompare([](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; }));
}

// 0x71009eb430
void OverWriteColor::draw(CommandBuffer& buffer) {
    _drawCore(buffer, false);
    if (m_EnablesBlendEX) {
        _drawCoreExBlend(buffer, false);
    }
}

// 0x71009ebbe0
bool OverWriteColor::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_Settings = Settings();
        m_EnablesBlendEX = false;
        m_EnablesBlendTexture = false;
        m_IsFillMode = false;
    }
    return event == 1;
}

}  // namespace gfx
