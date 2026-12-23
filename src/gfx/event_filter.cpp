// gfx::EventFilter: the event scripts' full-screen filter (fills, masks and the dark frame).
//
// Lambda numbers: main numbers drawCore's element filter $_0, _writeStencilOnDrawMask's $_1,
// _writeStencilOnLayerMask's $_2, the constructor's state and sampler lambdas $_3-$_7, and the
// depth-stencil setup at namespace scope $_8. $_8 is a namespace-scope constant (its type name is gfx::(anonymous)::$_8).

#include <cmath>
#include <cstring>

#include "fake.h"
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

// The frame buffer the filter draws into: the shared one in pass mode 2, else the scene's. The shared
// pointer is a temporary, released before the frame buffer is used (main does both atomics at every use).
inline FrameBuffer* GetTarget(const EventFilter& filter) {
    if (filter.m_PassMode == 2) {
        return std::shared_ptr<FrameBuffer>(filter.m_Manager->m_SharedFrameBuffer).get();
    }
    return std::shared_ptr<FrameBuffer>(filter.m_Manager->m_FrameBuffer).get();
}

// Binds the buffer of `constants` in use. The command buffer is chosen before the address is taken.
inline void BindConstants(CommandBuffer& buffer, s32 slot, nn::gfx::ShaderStage stage,
                          const UniformBuffer& constants) {
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = constants.gpuAddress();
    buffer.m_Buffers[current].SetConstantBuffer(slot, stage, address, constants.m_Size);
}

// Sets the depth-stencil state and setup that drawPicked applies to `elements` (as
// MaskedOffscreenRenderer::draw does).
inline void SetDepthStencil(element::Manager* elements, nn::gfx::DepthStencilState* state,
                            decltype(elements->m_DepthStencilSetup) setup) {
    elements->m_DepthStencilOverride = state;
    elements->m_DepthStencilSetup = setup;
}

}  // namespace

// 0x7100398a08
void EventFilter::drawCore(CommandBuffer& buffer) {
    s32 layerCount = m_LayerCount;
    // The masks bind only the lit buffer's depth-stencil target.
    std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->setDepthTarget(buffer);
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    bool hasDrawMask = _writeStencilOnDrawMask(buffer);
    if (m_MaskCallback != nullptr && m_MaskCallback()) {
        if (m_DrawMaskCallback != nullptr) {
            m_DrawMaskCallback(buffer);
        }
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    } else if (hasDrawMask) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }
    if (layerCount != 1) {
        GetTarget(*this)->setDepthTarget(buffer);
        m_Manager->setScreenViewport(buffer);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
        // Once, for every layer: the elements pick by whether their model has the component, and
        // each writes its own layer id.
        _writeStencilOnLayerMask(buffer, 0);
    }
    // The stencil the layers test: bit 0 the draw mask, then the layer's bits as the loop goes.
    s32 stencilRef = m_MaskMode == 1;
    if (m_UsesSpecialDarkFrame) {
        const nn::gfx::ColorTargetView* colorTarget = GetTarget(*this)->m_Colors[0]->m_Targets.get();
        buffer.current().SetRenderTargets(1, &colorTarget, nullptr);
        m_DarknessFrameShader->m_Program->Load(&buffer.current());
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        BindConstants(buffer, 4, nn::gfx::ShaderStage_Pixel, m_DarkFrameBuffer);
        nn::gfx::DescriptorSlot depthSlot = GetTarget(*this)->getDepthSlot();
        s32 current = buffer.m_Current;
        const nn::gfx::DescriptorSlot& samplerSlot = m_SamplerSlot;
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, depthSlot, samplerSlot);
        buffer.current().SetBlendState(&m_AlphaBlend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
    for (s32 i = 0; i < m_LayerCount; i++) {
        nn::gfx::DepthStencilState* state;
        if (layerCount == 1) {
            // The only layer clears the stencil as it is drawn.
            NVNdepthStencilState* nvnState = m_DepthStencil.GetNvnDepthStencilState();
            nvnDepthStencilStateSetStencilOp(nvnState, NVN_FACE_FRONT, NVN_STENCIL_OP_ZERO, NVN_STENCIL_OP_ZERO,
                                             NVN_STENCIL_OP_ZERO);
            nvnDepthStencilStateSetStencilOp(nvnState, NVN_FACE_BACK, NVN_STENCIL_OP_ZERO, NVN_STENCIL_OP_ZERO,
                                             NVN_STENCIL_OP_ZERO);
            m_DepthStencil.ToData()->nvnStencilFrontRef = stencilRef;
            m_DepthStencil.ToData()->nvnStencilBackRef = stencilRef;
            state = &m_DepthStencil;
        } else {
            // The last layer clears it, the ones before keep it.
            stencilRef |= i << 1;
            NVNstencilOp op = i == m_LayerCount - 1 ? NVN_STENCIL_OP_ZERO : NVN_STENCIL_OP_KEEP;
            NVNdepthStencilState* nvnState = m_MaskTest.GetNvnDepthStencilState();
            nvnDepthStencilStateSetStencilOp(nvnState, NVN_FACE_FRONT, op, op, op);
            nvnDepthStencilStateSetStencilOp(nvnState, NVN_FACE_BACK, op, op, op);
            m_MaskTest.ToData()->nvnStencilFrontRef = stencilRef;
            m_MaskTest.ToData()->nvnStencilBackRef = stencilRef;
            state = &m_MaskTest;
        }
        switch (m_Layers[i].m_FillType) {
        case FILL_NONE:
            GetTarget(*this)->setRenderTarget(buffer, 0);
            break;
        case FILL_COLOR:
            GetTarget(*this)->setRenderTargets(buffer);
            break;
        case FILL_BG:
            GetTarget(*this)->setRenderTargets(buffer);
            break;
        case FILL_MONO:
            GetTarget(*this)->setRenderTargets(buffer);
            break;
        default:
            break;
        }
        switch (m_Layers[i].m_FillType) {
        case FILL_NONE:
            m_BrightnessShader->m_Program->Load(&buffer.current());
            // The base object's state (blend mode 3), not this class's m_Blend.
            buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
            break;
        case FILL_COLOR:
            m_ColorShader->m_Program->Load(&buffer.current());
            buffer.current().SetBlendState(&m_AlphaBlend);
            break;
        case FILL_BG: {
            // The masking elements (shader 0x1e) show the background, seen with the layer's own camera constants.
            s32 count = m_Scene->m_ElementManager->pickup(
                element::MakeFilter([](const element::Element* e) { return e->m_ShaderType == 0x1e; }), 0);
            if (count > 0) {
                BindConstants(buffer, 2, nn::gfx::ShaderStage_Vertex, m_LayerExtras[i]);
                BindConstants(buffer, 2, nn::gfx::ShaderStage_Pixel, m_LayerExtras[i]);
                // Main binds this state whatever the layer count.
                buffer.current().SetDepthStencilState(&m_DepthStencil);
                BindConstants(buffer, 11, nn::gfx::ShaderStage_Pixel, m_LayerAlphas[i]);
                m_Manager->m_Renderer->clearDrawCache();
                m_Scene->m_ElementManager->drawPicked(buffer, 4, 0x25);
            }
            continue;
        }
        case FILL_MONO: {
            m_GrayscaleShader->m_Program->Load(&buffer.current());
            buffer.current().SetBlendState(&m_Blend);
            CaptureImage* capture = m_Manager->m_Renderer->find<CaptureImage>("CaptureImage");
            if (m_Layers[i].m_FillTypeChanged) {
                nn::gfx::TextureSubresource dstSubresource;
                dstSubresource.SetDefault();
                nn::gfx::TextureCopyRegion region;
                region.SetDefault();
                region.SetWidth(GetTarget(*this)->m_Width);
                region.SetHeight(GetTarget(*this)->m_Height);
                s32 current = buffer.m_Current;
                nn::gfx::Texture* destination = capture->m_StackBuffers[1]->m_Texture.get();
                nn::gfx::Texture* source = GetTarget(*this)->m_Colors[0]->m_Texture.get();
                buffer.m_Buffers[current].CopyImage(destination, dstSubresource, 0, 0, 0, source, region);
                nvnCommandBufferBarrier(buffer.currentNvn(),
                                        NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
                m_Layers[i].m_FillTypeChanged = false;
            }
            buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel,
                                                  capture->m_StackBuffers[1]->getSlot(), m_SamplerSlot);
            break;
        }
        default:
            // Main draws with whatever program is bound.
            break;
        }
        {
            const UniformBuffer& params = m_LayerParams[i];
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress address = params.gpuAddress();
            size_t size = params.m_Size;
            buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, size);
        }
        buffer.current().SetDepthStencilState(state);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }
}

// Inlined into drawCore.
bool EventFilter::_writeStencilOnDrawMask(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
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
    if (count > 0) {
        m_Camera->setConstantBuffer(buffer, true, true, false, false);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_MaskWrite);
        Renderer* renderer = m_Manager->m_Renderer;
        renderer->m_Views[11] = m_Camera->m_RenderView;
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, 5, 0x25);
    }
    return count > 0;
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

// The element manager's depth-stencil setup while the layer masks are drawn: each element writes its layer.
const auto LayerStencilSetup = [](SubRenderPass pass, nn::gfx::DepthStencilState& state, const element::Element* e,
                                  const element::Element* previous, bool first) {
    s32 layer = FindStencilLayer(e);
    state.ToData()->nvnStencilBackRef = layer;
    state.ToData()->nvnStencilFrontRef = layer;
};

}  // namespace

// The members' defaults are those onEvent(1) resets (the layers through their member initializers).
// 0x7100396d30
EventFilter::EventFilter(Manager& manager)
    : ScreenSpaceObj(manager, MakeStencilInitArg(3, true, 0, 7, 7, true)), m_Scene(nullptr),
      m_Camera(nullptr), m_DarkFrameCount(-1), m_MaskMode(0), m_PassMode(0), m_DrawStage(0),
      m_NoDepthTestWhenMask(false), m_LayerCount(1) {
    m_BrightnessShader = std::make_shared<Shader>("filter", "brightness");
    m_BrightnessShader->selectProgram();
    m_ColorShader = std::make_shared<Shader>("filter", "event_color");
    m_ColorShader->selectProgram();
    m_GrayscaleShader = std::make_shared<Shader>("filter", "grayscale");
    m_GrayscaleShader->selectProgram();
    m_DarknessFrameShader = std::make_shared<Shader>("filter", "darkness_frame");
    m_DarknessFrameShader->selectProgram();
    GpuMemory* memory = m_Manager->m_BufferMemory;
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerParams[i].initialize(memory, LAYER_PARAMS_SIZE);
        m_LayerParams[i].zero();
        m_LayerAlphas[i].initialize(memory, LAYER_ALPHA_SIZE);
        m_LayerAlphas[i].zero();
        m_LayerExtras[i].initialize(memory, LAYER_EXTRA_SIZE);
        m_LayerExtras[i].zero();
    }
    m_DarkFrameBuffer.initialize(memory, DARK_FRAME_BUFFER_SIZE);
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
        const std::function<void(nn::gfx::SamplerInfo&)>& setup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        };
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        if (setup) {
            setup(info);
        }
        m_Sampler.Initialize(&g_Manager->m_Device, info);
        m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);
    }
    // FAKE: __builtin_annotation(m_DarkFrames): keeps &m_DarkFrames[0] materialized before the
    // special dark frame's stores so the loop's base and constant are set up before the flag store
    // as in main (as in EventFilter::reset()).
    DarkFrame* dark = reinterpret_cast<DarkFrame*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(m_DarkFrames), "fake"));
    m_SpecialDarkColor = {nn::util::neon::VectorZero()};
    m_SpecialDarkAlpha = 1.0f;
    m_UsesSpecialDarkFrame = false;
    // Kept (possibly original): unroll_count(4): main's loop is unrolled by 4 from the first frame's
    // address; the default unroll forms the addresses from the last one.
#pragma clang loop unroll_count(4)
    for (s32 i = 0; i < DARK_FRAME_MAX; i++) {
        // The position and the radius are stored as one vector (as AddDarkFrameData).
        nn::util::VectorStore(reinterpret_cast<nn::util::Float4*>(&dark[i]),
                              math::Vec4(0.0f, 0.0f, 0.0f, -1.0f));
    }
}

// 0x7100397c78
EventFilter::~EventFilter() {
    m_Sampler.Finalize(&g_Manager->m_Device);
    util::FinalizeBlendState(&m_Blend);
    util::FinalizeBlendState(&m_AlphaBlend);
    m_MaskWrite.Finalize(&g_Manager->m_Device);
    m_LayerMaskWrite.Finalize(&g_Manager->m_Device);
    m_LayerMaskWriteNoDepth.Finalize(&g_Manager->m_Device);
    m_MaskTest.Finalize(&g_Manager->m_Device);
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerParams[i].finalize();
        m_LayerAlphas[i].finalize();
        m_LayerExtras[i].finalize();
    }
    m_DarkFrameBuffer.finalize();
    // Then the members' destructors: the two std::function members (not mapped), the states,
    // the buffers and the shaders.
}

// The dark frame shader's constants (names invented).
struct DarkFrameConstants {
    nn::util::Float4 m_Color;       // 0x000: rgb and the alpha
    nn::util::Float4 m_Frames[64];  // 0x010: the positions and radii
    s32 m_FrameCount;               // 0x410
};

// Maps the buffer the CPU writes this frame (calc has switched the buffers already).
template <class T>
static inline T* MapCurrent(UniformBuffer& buffer) {
    return static_cast<T*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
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
    s32 count = m_Scene->m_ElementManager->pickup(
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
    if (count <= 0) {
        return;
    }
    m_Camera->setConstantBuffer(buffer, true, true, false, false);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_LayerMaskWrite);
    Renderer* renderer = m_Manager->m_Renderer;
    renderer->m_Views[11] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    SetDepthStencil(m_Scene->m_ElementManager.get(), m_NoDepthTestWhenMask ? &m_LayerMaskWriteNoDepth : &m_LayerMaskWrite,
                    LayerStencilSetup);
    m_Scene->m_ElementManager->drawPicked(buffer, 1, 1);
    SetDepthStencil(m_Scene->m_ElementManager.get(), nullptr, nullptr);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
}

// nn::util's MatrixStore (the transpose) for the inverse view of calc.
// FAKE: the last row before the middle one, and FAKE_BARRIER after the first row and at the end: two more scheduling
// nodes give main's order of the two inverses and of these stores.
static inline void StoreInverseView(nn::util::FloatColumnMajor4x3* out,
                                    const nn::util::MatrixRowMajor4x3fType& source) {
    float32x4x2_t xz = vzipq_f32(source._m.val[0], source._m.val[2]);
    float32x4x2_t yw = vzipq_f32(source._m.val[1], source._m.val[3]);
    float32x4x2_t col01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t col23 = vzipq_f32(xz.val[1], yw.val[1]);
    vst1q_f32(out->m[0], col01.val[0]);
    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
    FAKE_BARRIER();
    vst1q_f32(out->m[2], col23.val[0]);
    vst1q_f32(out->m[1], col01.val[1]);
    FAKE_BARRIER();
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
            if (f32* params = MapCurrent<f32>(m_LayerParams[i])) {
                params[3] = std::exp2(layer.m_Brightness);
                m_LayerParams[i].unmap();
            }
            break;
        case FILL_COLOR:
            if (f32* params = MapCurrent<f32>(m_LayerParams[i])) {
                params[0] = SrgbToLinear(nn::util::VectorGetX(layer.m_Color));
                params[1] = SrgbToLinear(nn::util::VectorGetY(layer.m_Color));
                params[2] = SrgbToLinear(nn::util::VectorGetZ(layer.m_Color));
                params[3] = layer.m_Alpha;
                m_LayerParams[i].unmap();
            }
            break;
        case FILL_BG:
            if (f32* alpha = MapCurrent<f32>(m_LayerAlphas[i])) {
                alpha[0] = layer.m_Alpha;
                m_LayerAlphas[i].unmap();
            }
            // The camera's constants with the view's translation taken out.
            if (Camera::Uniform* extra = MapCurrent<Camera::Uniform>(m_LayerExtras[i])) {
                math::Vec3 eye(m_Camera->m_View->m_Eye);
                math::Mtx43 view = math::Mtx43::MakeTranslation(eye) * m_Camera->m_ViewMtx;
                math::Mtx44 viewProj = view * m_Camera->m_ProjMtx;
                math::Mtx43 invView(view);
                invView.Inverse();
                math::Mtx44 invViewProj(viewProj);
                invViewProj.Inverse();
                nn::util::MatrixStore(&extra->m_Proj, m_Camera->m_ProjMtx);
                nn::util::MatrixStore(&extra->m_ViewProj, viewProj);
                nn::util::MatrixStore(&extra->m_InvViewProj, invViewProj);
                math::Vec3 extraEye = invView.get_axis_w();
                extra->m_Eye.x = extraEye.get_x();
                extra->m_Eye.y = extraEye.get_y();
                StoreInverseView(&extra->m_InvView, invView);
                extra->m_Eye.z = extraEye.get_z();
                nn::util::MatrixStore(&extra->m_View, view);
                nn::util::MatrixStore(&extra->m_ShakeView, view);
                m_LayerExtras[i].unmap();
            }
            break;
        case FILL_MONO:
            if (f32* params = MapCurrent<f32>(m_LayerParams[i])) {
                params[3] = layer.m_FillStrength;
                m_LayerParams[i].unmap();
            }
            break;
        default:
            break;
        }
    }
    if (m_UsesSpecialDarkFrame) {
        if (DarkFrameConstants* constants = m_DarkFrameBuffer.map<DarkFrameConstants>()) {
            nn::util::VectorStore(&constants->m_Color,
                                  math::Vec4(nn::util::VectorGetX(m_SpecialDarkColor),
                                             nn::util::VectorGetY(m_SpecialDarkColor),
                                             nn::util::VectorGetZ(m_SpecialDarkColor), m_SpecialDarkAlpha));
            s32 count = m_DarkFrameCount + 1;
            for (s32 i = 0; i < count; i++) {
                nn::util::VectorStore(&constants->m_Frames[i],
                                      math::Vec4(vld1q_f32(&m_DarkFrames[i].m_Position.x)));
            }
            constants->m_FrameCount = count;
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
    if (event != 1) {
        return false;
    }
    setHiddenByScript(true);
    reset();
    return true;
}

}  // namespace gfx
