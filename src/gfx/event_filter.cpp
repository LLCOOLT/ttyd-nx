// gfx::EventFilter: the event scripts' full-screen filter (fills, masks and the dark frame).
//
// Lambda numbers: main numbers drawCore's element filter $_0, _writeStencilOnDrawMask's $_1,
// _writeStencilOnLayerMask's $_2, the constructor's state and sampler lambdas $_3-$_7, and the
// depth-stencil setup at namespace scope $_8. TODO: $_8 is used by drawCore but numbered last; the order of definitions
// that gives these numbers is not checked.

#include <cmath>

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"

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

// The element manager's depth-stencil setup while the layer masks are drawn: each element writes
// its layer.
// TODO: main stores the layer into the state's stencil reference words (the NVN state at 0x10 and
// 0x14); TDepthStencilState's storage is not mapped.
auto s_LayerStencilSetup = [](s32 pass, nn::gfx::DepthStencilState& state, const element::Element* e,
                              const element::Element* previous, bool first) {
    s32 layer = FindStencilLayer(e);
    (void)layer;
    (void)state;
};

}  // namespace

// Incomplete: the element passes are written; the layers' fills (the four fill types and the
// "CaptureImage" copy of type 3) and the dark frame's draw are only outlined (the function stays U).
// 0x7100398a08
void EventFilter::drawCore(CommandBuffer& buffer) {
    m_Manager->setScreenViewport(buffer);
    element::Manager* elements = m_Scene->m_ElementManager.get();
    // The masking elements (shader 0x1e) are drawn into the stencil first.
    if (elements->pickup([](const element::Element* e) { return e->m_ShaderType == 0x1e; }, 0) != 0) {
        _writeStencilOnDrawMask(buffer);
    }
    if (m_PassMode == 2) {
        for (s32 layer = 0; layer < m_LayerCount; layer++) {
            _writeStencilOnLayerMask(buffer, layer);
        }
    }
    bool masks = m_MaskMode == 1;
    (void)masks;
    // TODO: the dark frame (m_UsesSpecialDarkFrame): m_DarknessFrameShader with m_DarkFrameBuffer
    // as constant buffer 4 and the scene's constants as 2, m_AlphaBlend and the base states;
    // then for each layer by m_FillType: 0 m_BrightnessShader, 1 m_ColorShader, 2 the elements of
    // shader 0x1e drawn with model shader 4 and the layer's extras and alpha (constant buffers 2
    // and 11), 3 m_GrayscaleShader over a copy of "CaptureImage"; each with m_LayerParams as
    // constant buffer 4, m_MaskTest when masking, and a full-screen triangle.
}

// Incomplete (inlined into drawCore): the element query, the states and the draw are written; the
// scene constants (2) bound before are only named.
void EventFilter::_writeStencilOnDrawMask(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    elements->pickup(
        [this](const element::Element* e) {
            bool drawn = true;
            if (m_PassMode == 1) {
                s32 layer = e->m_BlendType;
                drawn = m_DrawStage == 2 ? static_cast<u32>(layer - 1) < 3 : (m_DrawStage != 1 || layer == 0);
            }
            return e->m_ShaderType == 0xd && drawn;
        },
        0);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_MaskWrite);
    elements->drawPicked(buffer, 5, 0x25);
}

// Incomplete (inlined into drawCore): the element query and the setup swap are written.
void EventFilter::_writeStencilOnLayerMask(CommandBuffer& buffer, s32 layer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    s32 count = elements->pickup(
        [layer](const element::Element* e) {
            // The opaque and cut-out shader types (the mask 0x631083e8015) of a model in `layer`.
            u32 type = e->m_ShaderType;
            if (type >= 0x2b || ((1ULL << type) & 0x631083e8015ULL) == 0) {
                return false;
            }
            return FindStencilLayer(e) == layer << 1;
        },
        0);
    if (count == 0) {
        return;
    }
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_LayerMaskWrite);
    elements->m_DepthStencilOverride = m_NoDepthTestWhenMask ? &m_LayerMaskWriteNoDepth : &m_LayerMaskWrite;
    std::function<void(s32, nn::gfx::DepthStencilState&, const element::Element*, const element::Element*, bool)>
        setup = s_LayerStencilSetup;
    setup.swap(elements->m_DepthStencilSetup);
    elements->drawPicked(buffer, 1, 1);
    elements->m_DepthStencilOverride = nullptr;
    setup.swap(elements->m_DepthStencilSetup);
}

// Incomplete: the shaders, constant buffers, states and sampler are written; the rest of the
// members' defaults are those onEvent(1) resets (the function stays U).
// 0x7100396d30
EventFilter::EventFilter(Manager& manager)
    : ScreenSpaceObj(manager, {3, true, 0, 7, 7, nn::gfx::ComparisonFunction_Equal, false}) {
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
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        info.SetDepthWriteEnabled(false);
        info.SetDepthTestEnabled(true);
        info.SetStencilTestEnabled(true);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditFrontStencilStateInfo().SetStencilRef(1);
        info.EditBackStencilStateInfo().SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_LayerMaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.EditFrontStencilStateInfo().SetStencilRef(0);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilReadMask(6);
        info.SetStencilWriteMask(6);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetStencilRef(0);
        info.SetDepthWriteEnabled(false);
        info.SetDepthTestEnabled(true);
        info.SetStencilTestEnabled(true);
    });
    util::InitializeDepthStencilState(&m_LayerMaskWriteNoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.EditFrontStencilStateInfo().SetStencilRef(0);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilReadMask(6);
        info.SetStencilWriteMask(6);
        info.EditFrontStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.EditBackStencilStateInfo().SetStencilRef(0);
        info.SetDepthWriteEnabled(false);
        info.SetDepthTestEnabled(false);
        info.SetStencilTestEnabled(true);
    });
    util::InitializeDepthStencilState(&m_MaskTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(false);
        info.SetDepthTestEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(7);
        info.SetStencilWriteMask(7);
        info.EditFrontStencilStateInfo().SetDefault();
        info.EditFrontStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        info.EditBackStencilStateInfo().SetDefault();
        info.EditBackStencilStateInfo().SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
    });
    {
        nn::gfx::SamplerInfo info;
        info.SetDefault();
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); }(
            info);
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

// Incomplete: the layers' brightness, colour and alpha are written; the extras' 0x1f0 bytes (the
// vectorised part) and the dark frame's packing are not decompiled yet (the function stays U).
// 0x710039813c
void EventFilter::calc() {
    ScreenSpaceObj::calc();
    for (s32 i = 0; i < m_LayerCount; i++) {
        const Layer& layer = m_Layers[i];
        switch (layer.m_FillType) {
        case FILL_NONE:
            if (f32* params = m_LayerParams[i].map<f32>()) {
                params[0] = std::exp2(layer.m_Brightness);
                m_LayerParams[i].unmap();
            }
            break;
        case FILL_COLOR:
            if (f32* params = m_LayerParams[i].map<f32>()) {
                params[0] = nn::util::VectorGetX(layer.m_Color);
                params[1] = nn::util::VectorGetY(layer.m_Color);
                params[2] = nn::util::VectorGetZ(layer.m_Color);
                params[3] = layer.m_Alpha;
                m_LayerParams[i].unmap();
            }
            if (f32* alpha = m_LayerAlphas[i].map<f32>()) {
                *alpha = layer.m_Alpha;
                m_LayerAlphas[i].unmap();
            }
            // TODO: the extras (m_LayerExtras[i]).
            break;
        default:
            // TODO: the other fill types' constants (the value at 0x24 goes to params[3]).
            break;
        }
    }
    // TODO: the dark frame: the special colour and alpha, then the frames up to
    // m_DarkFrameCount, into m_DarkFrameBuffer.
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
