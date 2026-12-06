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
      m_Position(nn::util::MakeVector3fType(0.0f, 0.0f, 0.0f)),
      m_Azimuth(180.0f),
      m_Altitude(0.0f),
      m_BlendWidth(0.0f),
      m_BlendPower(1.0f),
      m_WaveFrequency(1.0f),
      m_WaveAmplitude(0.0f),
      m_WaveSpeed(0.0f),
      m_SeedOffset(),
      m_PositionOffset(0.0f),
      m_EnablesAxisZBlend(false),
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
    s32 collectType = afterReflection ? 0x100 : 1;
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([collectType](const element::Element* e) {
            // The owner of an over-written element is its blend type (provisional reading).
            return e->m_ShaderType == 0x28 && e->m_CollectType == collectType &&
                   *static_cast<const s32*>(e->m_Owner.m_Object) == 0;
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
            const s32* blendType = e->m_Owner.get<s32>();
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
    buffer.current().ClearColor(&m_LdrBuffer->m_Targets[0], 1.0f, 1.0f, 1.0f, 0.0f, nullptr);
    if (!m_IsFillMode && m_EnablesBlendTexture) {
        DecalRenderer* decal = dynamic_cast<DecalRenderer*>(m_Manager->m_Renderer->findObj("DeferredDecal"));
        // The decals whose kinds include "owc_mask".
        std::function<bool(const DecalRenderer::LocalData&)> filter = [](const DecalRenderer::LocalData& data) {
            for (std::string kind : data.m_Kinds) {
                if (kind == "owc_mask") {
                    return true;
                }
            }
            return false;
        };
        if ((decal->m_HideFlags & 7) == 0) {
            decal->m_OverrideTarget = m_LdrBuffer;
            decal->m_OverrideBlend = &m_DecalBlend;
            decal->drawEx(buffer, static_cast<DecalRenderer::DrawPass>(7), false, false, filter);
            decal->m_OverrideTarget = nullptr;
            decal->m_OverrideBlend = nullptr;
        }
    }
    {
        std::shared_ptr<FrameBuffer> gbuffer = m_Manager->m_GBuffer;
        gbuffer->setRenderTarget(buffer, 0);
    }
    m_Manager->setScreenViewport(buffer);
    buffer.current().SetDepthStencilState(&m_DepthEqual);
    buffer.current().SetBlendState(&m_ExBlend);
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    m_UniformBuffer.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xc, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
    buffer.current().SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, m_LdrBuffer->getSlot(), m_LinearSampler.m_Slot);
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
    nn::util::Vector3fType direction = CalcLightDirection(m_Azimuth, m_Altitude);
    params->m_Position.x = m_Position._v[0] + m_SeedOffset._v[0];
    params->m_Position.y = m_Position._v[1] + m_SeedOffset._v[1];
    params->m_Position.z = m_Position._v[2] + m_SeedOffset._v[2];
    params->m_BlendWidth = m_BlendWidth;
    nn::util::VectorStore(&params->m_Direction, direction);
    params->m_BlendPower = m_BlendPower;
    params->m_WaveFrequency = m_WaveFrequency;
    params->m_WaveAmplitude = m_WaveAmplitude;
    params->m_WaveSpeed = m_WaveSpeed;
    params->m_PositionOffset = m_PositionOffset;
    params->m_Reserved[0] = 0;
    params->m_Reserved[1] = 0;
    params->m_AxisZBlend = m_EnablesAxisZBlend ? 1.0f : 0.0f;
    params->m_FillMode = m_IsFillMode ? 1.0f : 0.0f;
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
        m_Azimuth = 180.0f;
        m_Altitude = 0.0f;
        m_EnablesBlendEX = false;
        m_EnablesBlendTexture = false;
        m_BlendWidth = 0.0f;
        m_BlendPower = 1.0f;
        m_WaveAmplitude = 0.0f;
        m_WaveSpeed = 0.0f;
        m_WaveFrequency = 1.0f;
        m_SeedOffset = nn::util::Vector3fType();
        m_PositionOffset = 0.0f;
        m_EnablesAxisZBlend = false;
        m_IsFillMode = false;
        m_Position = nn::util::Vector3fType();
    }
    return event == 1;
}

}  // namespace gfx
