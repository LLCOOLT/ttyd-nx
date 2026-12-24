// gfx::EventFilter: the event scripts' full-screen filter: fills, masks and the dark frame.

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

/**
 * The layer of an element's model: its EventFilterComponent's, moved to the stencil bits 1 and 2, or 0
 * without one.
 */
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

/** The frame buffer the filter draws into: the shared one with PASS_AFTER_POST, else the scene's. */
inline FrameBuffer* GetTarget(const EventFilter& filter) {
    if (filter.m_PassMode == EventFilter::PASS_AFTER_POST) {
        return std::shared_ptr<FrameBuffer>(filter.m_Manager->m_SharedFrameBuffer).get();
    }
    return std::shared_ptr<FrameBuffer>(filter.m_Manager->m_FrameBuffer).get();
}

/** Binds the buffer of `constants` in use as constant buffer `slot` of `stage`. */
inline void BindConstants(CommandBuffer& buffer, s32 slot, nn::gfx::ShaderStage stage,
                          const UniformBuffer& constants) {
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = constants.gpuAddress();
    buffer.m_Buffers[current].SetConstantBuffer(slot, stage, address, constants.m_Size);
}

/**
 * Sets the depth-stencil state and setup that drawPicked applies to `elements` (as
 * MaskedOffscreenRenderer::draw does).
 */
inline void SetDepthStencil(element::Manager* elements, nn::gfx::DepthStencilState* state,
                            decltype(elements->m_DepthStencilSetup) setup) {
    elements->m_DepthStencilOverride = state;
    elements->m_DepthStencilSetup = setup;
}

}  // namespace

/** Draws the filter in the stage m_DrawStage names. */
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
            // The masking elements (RENDER_CATEGORY_EVENT_FILTER_MASK) show the background, seen with the
            // layer's own camera constants.
            s32 count = m_Scene->m_ElementManager->pickup(element::MakeFilter([](const element::Element* e) {
                                                              return e->m_RenderCategory ==
                                                                     RENDER_CATEGORY_EVENT_FILTER_MASK;
                                                          }),
                                                          0);
            if (count > 0) {
                BindConstants(buffer, 2, nn::gfx::ShaderStage_Vertex, m_LayerExtras[i]);
                BindConstants(buffer, 2, nn::gfx::ShaderStage_Pixel, m_LayerExtras[i]);
                // Bound whatever the layer count is.
                buffer.current().SetDepthStencilState(&m_DepthStencil);
                BindConstants(buffer, 11, nn::gfx::ShaderStage_Pixel, m_LayerAlphas[i]);
                m_Manager->m_Renderer->clearDrawCache();
                m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_AUTO);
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
            // Draws with whatever program is bound.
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

/**
 * Marks the stencil where the scene's elements of RENDER_CATEGORY_OTHERS_NO_DRAW that belong to the layer drawn
 * are, with the scene's camera; false when none is picked.
 */
bool EventFilter::_writeStencilOnDrawMask(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([this](const element::Element* e) {
            bool isShader = e->m_RenderCategory == RENDER_CATEGORY_OTHERS_NO_DRAW;
            bool drawn = true;
            if (m_PassMode == PASS_ALSO_OVER_OPAQUE) {
                s32 layer = e->m_BlendType;
                if (m_DrawStage == DRAW_STAGE_OVER_OPAQUE) {
                    drawn = layer == 0;
                } else if (m_DrawStage == DRAW_STAGE_OWN_PLACE) {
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
        renderer->m_Views[COLLECT_TYPE_GFX_FILTER_MASK] = m_Camera->m_RenderView;
        m_Manager->m_Renderer->clearDrawCache();
        m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
    }
    return count > 0;
}

namespace {

/** The arguments of a stencil-tested filter. */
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

/**
 * The element manager's depth-stencil setup while the layer masks are drawn: each element writes its layer.
 */
const auto LayerStencilSetup = [](SubRenderPass pass, nn::gfx::DepthStencilState& state, const element::Element* e,
                                  const element::Element* previous, bool first) {
    s32 layer = FindStencilLayer(e);
    state.ToData()->nvnStencilBackRef = layer;
    state.ToData()->nvnStencilFrontRef = layer;
};

}  // namespace

/** The members' defaults are those reset() puts back. */
EventFilter::EventFilter(Manager& manager)
    : ScreenSpaceObj(manager, MakeStencilInitArg(util::BLEND_MODE_MULTIPLY, true, 0, 7, 7, true)), m_Scene(nullptr),
      m_Camera(nullptr), m_DarkFrameCount(-1), m_MaskMode(0), m_PassMode(PASS_DEFAULT),
      m_DrawStage(DRAW_STAGE_ALL),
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
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false);
    util::InitializeBlendState(&m_AlphaBlend, util::BLEND_MODE_ALPHA, 2, nn::gfx::ChannelMask_All, true);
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
    // FAKE: the address goes through __builtin_annotation, which has no effect.
    DarkFrame* dark = reinterpret_cast<DarkFrame*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(m_DarkFrames), "fake"));
    m_SpecialDarkColor = {nn::util::neon::VectorZero()};
    m_SpecialDarkAlpha = 1.0f;
    m_UsesSpecialDarkFrame = false;
    // Kept (possibly original): the pragma unrolls the loop by four.
#pragma clang loop unroll_count(4)
    for (s32 i = 0; i < DARK_FRAME_MAX; i++) {
        nn::util::VectorStore(reinterpret_cast<nn::util::Float4*>(&dark[i]),
                              math::Vec4(0.0f, 0.0f, 0.0f, -1.0f));
    }
}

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
}

/** The dark frame shader's constants. */
struct DarkFrameConstants {
    nn::util::Float4 m_Color;       // 0x000: rgb and the alpha
    nn::util::Float4 m_Frames[64];  // 0x010: the positions and radii
    s32 m_FrameCount;               // 0x410
};

/** Maps the buffer the CPU writes this frame (calc has switched the buffers already). */
template <class T>
static inline T* MapCurrent(UniformBuffer& buffer) {
    return static_cast<T*>(buffer.m_Buffers[buffer.m_Current].m_Buffer.Map());
}

/** An sRGB colour value as a linear one. */
static inline f32 SrgbToLinear(f32 c) {
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return std::pow((c + 0.055f) / 1.055f, 2.4f);
}

/** Writes the layer of every model that has an EventFilterComponent into the stencil. `layer` is not used. */
void EventFilter::_writeStencilOnLayerMask(CommandBuffer& buffer, s32 layer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        element::MakeFilter([](const element::Element* e) {
            // The elements the scenes draw themselves, of models that have an EventFilterComponent.
            switch (e->m_RenderCategory) {
            case RENDER_CATEGORY_DEFAULT:
            case RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER:
            case RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL:
            case RENDER_CATEGORY_MONITOR:
            case RENDER_CATEGORY_ANISO_COATING:
            case RENDER_CATEGORY_SPARKLY_COATING:
            case RENDER_CATEGORY_HIGHLIGHT_COATING:
            case RENDER_CATEGORY_UNUSED_20:
            case RENDER_CATEGORY_UNUSED_21:
            case RENDER_CATEGORY_UNUSED_27:
            case RENDER_CATEGORY_INSIDE_SHADOW:
            case RENDER_CATEGORY_UNUSED_36:
            case RENDER_CATEGORY_AFTER_UI:
            case RENDER_CATEGORY_AURORA_COATING:
            case RENDER_CATEGORY_UNUSED_42:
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
    renderer->m_Views[COLLECT_TYPE_GFX_FILTER_MASK] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    SetDepthStencil(m_Scene->m_ElementManager.get(), m_NoDepthTestWhenMask ? &m_LayerMaskWriteNoDepth : &m_LayerMaskWrite,
                    LayerStencilSetup);
    m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND, MODEL_SHADER_SHADOW);
    SetDepthStencil(m_Scene->m_ElementManager.get(), nullptr, nullptr);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
}

/** Stores the transpose of the inverse view (nn::util's MatrixStore). */
// FAKE: the last row goes before the middle one, and FAKE_BARRIER, which has no effect, keeps the order of
// the writes.
static inline void StoreInverseView(nn::util::FloatColumnMajor4x3* out,
                                    const nn::util::MatrixRowMajor4x3fType& source) {
    float32x4x2_t xz = vzipq_f32(source._m.val[0], source._m.val[2]);
    float32x4x2_t yw = vzipq_f32(source._m.val[1], source._m.val[3]);
    float32x4x2_t col01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t col23 = vzipq_f32(xz.val[1], yw.val[1]);
    vst1q_f32(out->m[0], col01.val[0]);
    // FAKE: FAKE_BARRIER has no effect; it keeps the order of the writes.
    FAKE_BARRIER();
    vst1q_f32(out->m[2], col23.val[0]);
    vst1q_f32(out->m[1], col01.val[1]);
    FAKE_BARRIER();
}

/** Writes the layers' and the dark frame's constant buffers. */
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

/** Draws the filter in its own place unless the pass mode draws it elsewhere. */
void EventFilter::draw(CommandBuffer& buffer) {
    // PASS_AFTER_POST and PASS_OVER_EFFECTS: the render objects that wld::GfxObj makes for them draw the
    // filter.
    if ((m_PassMode & ~1) == PASS_AFTER_POST) {
        return;
    }
    m_DrawStage = DRAW_STAGE_OWN_PLACE;
    drawCore(buffer);
}

/** EVENT_RESET_SCRIPT_SETTINGS resets the filter and hides it. */
bool EventFilter::onEvent(s32 event, const void* arg) {
    if (event != Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        return false;
    }
    setHiddenByScript(true);
    reset();
    return true;
}

}  // namespace gfx
