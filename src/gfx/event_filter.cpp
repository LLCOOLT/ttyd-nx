// gfx::EventFilter: the event scripts' full-screen filter (fills, masks and the dark frame).
//
// Lambda numbers: main numbers drawCore's element filter $_0, _writeStencilOnDrawMask's $_1,
// _writeStencilOnLayerMask's $_2, the constructor's state and sampler lambdas $_3-$_7, and the
// depth-stencil setup at namespace scope $_8. TODO: $_8 is used by drawCore but numbered last; the order of definitions
// that gives these numbers is not checked.

#include <cmath>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(EventFilter, m_LayerParams) == 0x668, "");
static_assert(offsetof(EventFilter, m_DarkFrameBuffer) == 0xa28, "");
static_assert(offsetof(EventFilter, m_AlphaBlend) == 0xb60, "");
static_assert(offsetof(EventFilter, m_Sampler) == 0x1cc0, "");

namespace {

// The layer of an element's model: its EventFilterComponent's, doubled into the stencil bits
// 1-2, or 0 without one.
s32 FindStencilLayer(const element::Element* e) {
    Shape* shape = e->m_Owner.get<Shape>();
    if (shape == nullptr) {
        return 0;
    }
    // Shape::m_Model is the shape's DefaultObj (the Shape constructor stores its model there).
    const std::map<u16, ModelComponent*>& components =
        static_cast<const models::DefaultObj*>(shape->m_Model)->m_Components;
    std::map<u16, ModelComponent*>::const_iterator it = components.find(EventFilterComponent::KIND);
    if (it == components.end() || it->second == nullptr) {
        return 0;
    }
    return static_cast<EventFilterComponent*>(it->second)->m_LayerId << 1;
}

// Binds the depth-stencil target alone: the mask passes write only the stencil.
void BindDepthOnly(CommandBuffer& buffer, nn::gfx::DepthStencilView* depth) {
    if (depth != nullptr) {
        nvnCommandBufferSetRenderTargets(buffer.currentNvn(), 0, nullptr, nullptr, depth->ToData()->pNvnTexture,
                                         depth->ToData()->pNvnTextureView);
    }
}

}  // namespace

// 0x7100398a08
void EventFilter::drawCore(CommandBuffer& buffer) {
    s32 layerCount = m_LayerCount;
    // The masks bind only the lit buffer's depth-stencil target.
    BindDepthOnly(buffer, std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthTarget());
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    element::Manager* elements = m_Scene->m_ElementManager.get();
    // The masking elements (shader 0x1e) are drawn into the stencil first.
    auto isMask = element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x1e; });
    s32 maskCount = elements->pickup(isMask, 0);
    if (maskCount > 0) {
        _writeStencilOnDrawMask(buffer);
    }
    if (m_MaskCallback != nullptr && m_MaskCallback()) {
        if (m_DrawMaskCallback != nullptr) {
            m_DrawMaskCallback(buffer);
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    } else if (maskCount > 0) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }
    if (layerCount != 1) {
        std::shared_ptr<FrameBuffer> fb = m_PassMode == 2 ? m_Manager->m_SharedFrameBuffer : m_Manager->m_FrameBuffer;
        BindDepthOnly(buffer, fb->getDepthTarget());
        m_Manager->setScreenViewport(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        // Once, for every layer: the elements pick by whether their model has the component, and
        // each writes its own layer id.
        _writeStencilOnLayerMask(buffer, 0);
    }
    bool masks = m_MaskMode == 1;
    if (m_UsesSpecialDarkFrame) {
        std::shared_ptr<FrameBuffer> fb = m_PassMode == 2 ? m_Manager->m_SharedFrameBuffer : m_Manager->m_FrameBuffer;
        const nn::gfx::ColorTargetView* colorTarget = fb->m_Colors[0]->m_Targets.get();
        buffer.current().SetRenderTargets(1, &colorTarget, nullptr);
        m_DarknessFrameShader->load(buffer.current());
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        {
            nn::gfx::GpuAddress address;
            m_DarkFrameBuffer.getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_DarkFrameBuffer.m_Size);
        }
        nn::gfx::DescriptorSlot depthSlot =
            (m_PassMode == 2 ? std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)
                             : std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer))
                ->getDepthBuffer()
                ->getSlot();
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, m_SamplerSlot);
        buffer.current().SetBlendState(&m_AlphaBlend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().Draw(nn::gfx::PrimitiveTopology_TriangleList, 3, 0);
    }
    for (s32 i = 0; i < m_LayerCount; i++) {
        nn::gfx::DepthStencilState* state;
        if (layerCount == 1) {
            nvnDepthStencilStateSetStencilFunc(m_DepthStencil.GetNvnDepthStencilState(), NVN_FACE_FRONT, 2);
            nvnDepthStencilStateSetStencilFunc(m_DepthStencil.GetNvnDepthStencilState(), NVN_FACE_BACK, 2);
            m_DepthStencil.ToData()->nvnStencilBackRef = masks;
            m_DepthStencil.ToData()->nvnStencilFrontRef = masks;
            state = &m_DepthStencil;
        } else {
            u32 ref = (masks ? 1 : 0) | (i << 1);
            s32 func = (i == m_LayerCount - 1) ? 2 : 1;
            nvnDepthStencilStateSetStencilFunc(m_MaskTest.GetNvnDepthStencilState(), NVN_FACE_FRONT, func);
            nvnDepthStencilStateSetStencilFunc(m_MaskTest.GetNvnDepthStencilState(), NVN_FACE_BACK, func);
            m_MaskTest.ToData()->nvnStencilBackRef = ref;
            m_MaskTest.ToData()->nvnStencilFrontRef = ref;
            state = &m_MaskTest;
        }
        if (m_Layers[i].m_FillType <= FILL_MONO) {
            std::shared_ptr<FrameBuffer> fb =
                m_PassMode == 2 ? m_Manager->m_SharedFrameBuffer : m_Manager->m_FrameBuffer;
            if (m_Layers[i].m_FillType == FILL_NONE) {
                const nn::gfx::ColorTargetView* colorTarget = fb->m_Colors[0]->m_Targets.get();
                buffer.current().SetRenderTargets(1, &colorTarget, fb->getDepthTarget());
            } else {
                buffer.current().SetRenderTargets(fb->m_ColorCount, fb->m_ColorTargets, fb->getDepthTarget());
            }
        }
        switch (m_Layers[i].m_FillType) {
        case FILL_NONE:
            m_BrightnessShader->load(buffer.current());
            buffer.current().SetBlendState(&m_Blend);
            break;
        case FILL_COLOR:
            m_ColorShader->load(buffer.current());
            buffer.current().SetBlendState(&m_AlphaBlend);
            break;
        case FILL_BG:
            if (elements->pickup(isMask, 0) > 0) {
                m_Camera->setConstantBuffer(buffer, true, true, false, false);
                buffer.current().SetDepthStencilState(state);
                {
                    nn::gfx::GpuAddress address;
                    m_LayerAlphas[i].getGpuAddress(&address);
                    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, m_LayerAlphas[i].m_Size);
                }
                m_Manager->m_Renderer->clearDrawCache();
                elements->drawPicked(buffer, 4, 0x25);
            }
            continue;
        case FILL_MONO: {
            m_GrayscaleShader->load(buffer.current());
            buffer.current().SetBlendState(&m_AlphaBlend);
            CaptureImage* capture = m_Manager->m_Renderer->find<CaptureImage>("CaptureImage");
            if (m_Layers[i].m_FillTypeChanged) {
                nn::gfx::TextureSubresource dstSub;
                dstSub.SetDefault();
                nn::gfx::TextureCopyRegion region;
                region.SetDefault();
                region.SetWidth(
                    (m_PassMode == 2 ? std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)
                                     : std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer))
                        ->m_Width);
                region.SetHeight(
                    (m_PassMode == 2 ? std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)
                                     : std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer))
                        ->m_Height);
                buffer.current().CopyImage(
                    capture->m_StackBuffers[0]->m_Texture.get(), dstSub, 0, 0, 0,
                    (m_PassMode == 2 ? std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)
                                     : std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer))
                        ->m_Colors[0]
                        ->m_Texture.get(),
                    region);
                nvnCommandBufferBarrier(buffer.currentNvn(),
                                        NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
                m_Layers[i].m_FillTypeChanged = false;
            }
            nn::gfx::DescriptorSlot slot = capture->m_StackBuffers[0]->getSlot();
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
            break;
        }
        default:
            continue;
        }
        {
            nn::gfx::GpuAddress address;
            m_LayerParams[i].getGpuAddress(&address);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_LayerParams[i].m_Size);
        }
        buffer.current().SetDepthStencilState(state);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        buffer.current().Draw(nn::gfx::PrimitiveTopology_TriangleList, 3, 0);
    }
}

// Inlined into drawCore.
void EventFilter::_writeStencilOnDrawMask(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    elements->pickup(
        element::MakeFilter([this](const element::Element* e) {
            bool isShader = e->m_ShaderType == 0xd;
            bool drawn = true;
            if (m_PassMode == 1) {
                s32 layer = e->m_BlendType;
                if (m_DrawStage == 1) {
                    drawn = layer == 0;
                } else if (m_DrawStage == 2) {
                    drawn = static_cast<u32>(layer - 1) < 3;
                }
            }
            return isShader && drawn;
        }),
        0);
    m_Camera->setConstantBuffer(buffer, true, true, false, false);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_MaskWrite);
    m_Manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    elements->drawPicked(buffer, 5, 0x25);
}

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

// Incomplete: the shaders, constant buffers, states and sampler are written; the rest of the
// members' defaults are those onEvent(1) resets (the function stays U).
// 0x7100396d30
EventFilter::EventFilter(Manager& manager)
    : ScreenSpaceObj(manager, MakeStencilInitArg(3, true, 0, 7, 7, true)) {
    m_BrightnessShader = std::make_shared<Shader>("filter", "brightness");
    m_BrightnessShader->selectProgram();
    m_ColorShader = std::make_shared<Shader>("filter", "event_color");
    m_ColorShader->selectProgram();
    m_GrayscaleShader = std::make_shared<Shader>("filter", "grayscale");
    m_GrayscaleShader->selectProgram();
    m_DarknessFrameShader = std::make_shared<Shader>("filter", "darkness_frame");
    m_DarknessFrameShader->selectProgram();
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerParams[i].initialize(m_Manager->m_BufferMemory, LAYER_PARAMS_SIZE);
        m_LayerParams[i].zero();
    }
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerAlphas[i].initialize(m_Manager->m_BufferMemory, LAYER_ALPHA_SIZE);
        m_LayerAlphas[i].zero();
    }
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerExtras[i].initialize(m_Manager->m_BufferMemory, LAYER_EXTRA_SIZE);
        m_LayerExtras[i].zero();
    }
    m_DarkFrameBuffer.initialize(m_Manager->m_BufferMemory, DARK_FRAME_BUFFER_SIZE);
    m_DarkFrameBuffer.zero();
    util::InitializeBlendState(&m_Blend, 0, 1, nn::gfx::ChannelMask_All, false);
    util::InitializeBlendState(&m_AlphaBlend, 1, 2, nn::gfx::ChannelMask_All, true);
    util::InitializeDepthStencilState(&m_MaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(7);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditFrontStencilStateInfo().SetStencilRef(1);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_LayerMaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(6);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(6);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditFrontStencilStateInfo().SetStencilRef(0);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetStencilRef(0);
    });
    util::InitializeDepthStencilState(&m_LayerMaskWriteNoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(6);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(false);
        info.SetStencilReadMask(6);
        info.EditFrontStencilStateInfo().SetStencilRef(0);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetStencilRef(0);
    });
    util::InitializeDepthStencilState(&m_MaskTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        info.EditFrontStencilStateInfo().SetDefault();
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        info.EditFrontStencilStateInfo().SetStencilRef(0);
        info.EditBackStencilStateInfo().SetDefault();
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        info.EditBackStencilStateInfo().SetStencilRef(0);
    });
    {
        nn::gfx::SamplerInfo info;
        info.SetDefault();
        std::function<void(nn::gfx::SamplerInfo&)> setup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        };
        if (setup) {
            setup(info);
        }
        m_Sampler.Initialize(&m_Manager->m_Device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_SpecialDarkColor = {nn::util::neon::VectorZero()};
    m_SpecialDarkAlpha = 1.0f;
    onEvent(1, nullptr);
}

// 0x7100397c78
EventFilter::~EventFilter() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    util::FinalizeBlendState(&m_Blend);
    util::FinalizeBlendState(&m_AlphaBlend);
    m_MaskWrite.Finalize(&g_Manager->m_Device);
    m_LayerMaskWrite.Finalize(&g_Manager->m_Device);
    m_LayerMaskWriteNoDepth.Finalize(&g_Manager->m_Device);
    m_MaskTest.Finalize(&g_Manager->m_Device);
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerParams[i].finalize();
    }
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerAlphas[i].finalize();
    }
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerExtras[i].finalize();
    }
    m_DarkFrameBuffer.finalize();
    // Then the members' destructors: the two std::function members (not mapped), the states,
    // the buffers and the shaders.
}

static inline f32 SrgbToLinear(f32 c) {
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

// Inlined into drawCore.
// The layer argument is not used: the pick takes every element whose model has an EventFilterComponent.
void EventFilter::_writeStencilOnLayerMask(CommandBuffer& buffer, s32 layer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 count = elements->pickup(
        element::MakeFilter([](const element::Element* e) {
            // The opaque and cut-out shader types (the mask 0x631083e8015) that have an EventFilterComponent.
            switch (e->m_ShaderType) {
            case 0: case 2: case 4: case 15: case 17: case 18: case 19: case 20:
            case 21: case 27: case 32: case 36: case 37: case 41: case 42:
                break;
            default:
                return false;
            }
            Shape* shape = e->m_Owner.get<Shape>();
            if (shape == nullptr) {
                return false;
            }
            const std::map<u16, ModelComponent*>& components =
                static_cast<const models::DefaultObj*>(shape->m_Model)->m_Components;
            std::map<u16, ModelComponent*>::const_iterator it = components.find(EventFilterComponent::KIND);
            if (it != components.end() && it->second != nullptr) {
                return true;
            }
            return false;
        }),
        0);
    if (count == 0) {
        return;
    }
    m_Camera->setConstantBuffer(buffer, true, true, false, false);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_LayerMaskWrite);
    m_Manager->m_Renderer->m_Views[11] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    elements->m_DepthStencilOverride = m_NoDepthTestWhenMask ? &m_LayerMaskWriteNoDepth : &m_LayerMaskWrite;
    std::function<void(s32, nn::gfx::DepthStencilState&, const element::Element*, const element::Element*, bool)>
        // The element manager's depth-stencil setup while the layer masks are drawn: each element writes
        // its layer.
        setup = [](s32 pass, nn::gfx::DepthStencilState& state, const element::Element* e,
                   const element::Element* previous, bool first) {
            s32 layer = FindStencilLayer(e);
            state.ToData()->nvnStencilBackRef = layer;
            state.ToData()->nvnStencilFrontRef = layer;
        };
    setup.swap(elements->m_DepthStencilSetup);
    elements->drawPicked(buffer, 1, 1);
    elements->m_DepthStencilOverride = nullptr;
    setup.swap(elements->m_DepthStencilSetup);
}

// 0x710039813c
void EventFilter::calc() {
    ScreenSpaceObj::calc();
    for (s32 i = 0; i < m_LayerCount; i++) {
        m_LayerParams[i].m_Current ^= 1;
        m_LayerAlphas[i].m_Current ^= 1;
        m_LayerExtras[i].m_Current ^= 1;
        const Layer& layer = m_Layers[i];
        switch (layer.m_FillType) {
        case FILL_NONE:
            if (f32* params = static_cast<f32*>(m_LayerParams[i].m_Buffers[m_LayerParams[i].m_Current].m_Buffer.Map())) {
                params[3] = std::exp2(layer.m_Brightness);
                m_LayerParams[i].unmap();
            }
            break;
        case FILL_COLOR:
            if (f32* params = m_LayerParams[i].map<f32>()) {
                params[0] = SrgbToLinear(nn::util::VectorGetX(layer.m_Color));
                params[1] = SrgbToLinear(nn::util::VectorGetY(layer.m_Color));
                params[2] = SrgbToLinear(nn::util::VectorGetZ(layer.m_Color));
                params[3] = layer.m_Alpha;
                m_LayerParams[i].unmap();
            }
            if (Camera::Uniform* extra = m_LayerExtras[i].map<Camera::Uniform>()) {
                math::Mtx43 view = m_Camera->m_ViewMtx;
                math::Vec3 eye(m_Camera->m_View->m_Eye);
                math::Vec3 trans = math::Vec3Static::Transform(eye, view);
                view.set_axis_w(trans);
                math::Mtx43 invView(view);
                invView.Inverse();
                math::Mtx44 viewProj = view * m_Camera->m_ProjMtx;
                math::Mtx44 invProj(m_Camera->m_ProjMtx);
                invProj.Inverse();
                math::Mtx44 invViewProj(viewProj);
                invViewProj.Inverse();
                nn::util::MatrixStore(&extra->m_View, view);
                nn::util::MatrixStore(&extra->m_InvView, invView);
                nn::util::MatrixStore(&extra->m_ShakeView, view);
                nn::util::MatrixStore(&extra->m_Proj, m_Camera->m_ProjMtx);
                nn::util::MatrixStore(&extra->m_ViewProj, viewProj);
                nn::util::MatrixStore(&extra->m_InvProj, invProj);
                nn::util::MatrixStore(&extra->m_InvViewProj, invViewProj);
                m_LayerExtras[i].unmap();
            }
            break;
        case FILL_BG:
            if (f32* params = m_LayerParams[i].map<f32>()) {
                params[3] = layer.m_FillStrength;
                m_LayerParams[i].unmap();
            }
            break;
        case FILL_MONO:
            if (f32* params = m_LayerParams[i].map<f32>()) {
                params[2] = layer.m_FillStrength;
                params[3] = layer.m_Alpha;
                m_LayerParams[i].unmap();
            }
            break;
        default:
            break;
        }
    }
    if (m_UsesSpecialDarkFrame) {
        if (u8* buf = m_DarkFrameBuffer.map<u8>()) {
            f32* color = reinterpret_cast<f32*>(buf);
            color[0] = nn::util::VectorGetX(m_SpecialDarkColor);
            color[1] = nn::util::VectorGetY(m_SpecialDarkColor);
            color[2] = nn::util::VectorGetZ(m_SpecialDarkColor);
            color[3] = m_SpecialDarkAlpha;
            s32 count = m_DarkFrameCount + 1;
            DarkFrame* frames = reinterpret_cast<DarkFrame*>(buf + 0x10);
            for (s32 i = 0; i < count; i++) {
                frames[i] = m_DarkFrames[i];
            }
            *reinterpret_cast<s32*>(buf + 0x410) = count;
            m_DarkFrameBuffer.unmap();
        }
    }
}

// 0x71003989e8
void EventFilter::draw(CommandBuffer& buffer) {
    // Pass modes 2 and 3 draw the filter from the scenes (drawCore with another stage).
    if ((m_PassMode & ~1) == 2) {
        return;
    }
    m_DrawStage = 2;
    drawCore(buffer);
}

// 0x7100399d94
bool EventFilter::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        for (Layer& layer : m_Layers) {
            layer.m_Brightness = 0.0f;
            layer.m_Color = {nn::util::neon::VectorZero()};
            layer.m_Alpha = 0.0f;
            layer.m_FillType = FILL_NONE;
        }
        setHiddenByScript(true);
        m_MaskMode = 0;
        m_PassMode = 0;
        m_DrawStage = 0;
        m_LayerCount = 1;
        m_UsesSpecialDarkFrame = false;
        m_SpecialDarkColor = {nn::util::neon::VectorZero()};
        m_SpecialDarkAlpha = 1.0f;
        m_DarkFrameCount = -1;
        for (DarkFrame& frame : m_DarkFrames) {
            frame.m_Position = {0.0f, 0.0f, 0.0f};
            frame.m_Radius = -1.0f;
        }
        m_NoDepthTestWhenMask = false;
    }
    return event == 1;
}

}  // namespace gfx
