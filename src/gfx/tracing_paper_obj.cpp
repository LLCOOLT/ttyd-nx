// gfx::TracingPaperObj: shapes seen as shadows behind paper. Keep the functions in this order: the names of
// the file's lambdas are numbered by it.

#include "gfx/tracing_paper_obj.h"

#include <cmath>
#include <string>
#include <utility>

#include "fake.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/param_archive.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/tracing_paper_component.h"
#include "gfx/util/state.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

namespace {

/** `prefix` followed by `index`. */
std::string IndexedName(const std::string& prefix, s32 index) {
    return prefix + std::to_string(index);
}

/** Builds `state` for one render target, described by the default description changed by `setup`. */
template <class F>
void InitializeBlendTarget(nn::gfx::BlendState* state, F&& setup) {
    nn::gfx::BlendStateInfo info = {};
    info.SetDefault();
    nn::gfx::BlendTargetStateInfo* target = new nn::gfx::BlendTargetStateInfo();
    target->SetDefault();
    setup(*target);
    info.SetBlendTargetStateInfoArray(target, 1);
    size_t size = nn::gfx::BlendState::GetRequiredMemorySize(info);
    state->SetMemory(mem::g_Manager->Alloc(size, 8, 3), size);
    state->Initialize(&g_Manager->m_Device, info);
    delete target;
}

}  // namespace

static_assert(offsetof(TracingPaperObj, m_Groups) == 0x630, "");
static_assert(offsetof(TracingPaperObj, m_LayerBuffer) == 0x658, "");
static_assert(offsetof(TracingPaperObj, m_Models) == 0x680, "");
static_assert(offsetof(TracingPaperObj, m_SceneBuffer) == 0x698, "");
static_assert(offsetof(TracingPaperObj, m_LayerBuffers) == 0x738, "");
static_assert(offsetof(TracingPaperObj, m_ElementManager) == 0xaf8, "");
static_assert(offsetof(TracingPaperObj, m_LayerBlend) == 0xb00, "");
static_assert(offsetof(TracingPaperObj, m_Sampler) == 0xba0, "");
static_assert(offsetof(TracingPaperObj, m_Layer) == 0xc20, "");
static_assert(offsetof(TracingPaperObj, m_AlbedoMulColor) == 0xc30, "");
static_assert(offsetof(TracingPaperObj, m_Lights[TracingPaperObj::LIGHT_COUNT]) == 0xca0, "");
static_assert(offsetof(TracingPaperObj, m_LayerAlphaScale) == 0xd04, "");
static_assert(offsetof(TracingPaperObj, m_IsDirty) == 0xd19, "");
static_assert(offsetof(TracingPaperObj, m_LastEmptyLayer) == 0xd24, "");

/** Draws every tracing paper element as one layer. */
void TracingPaperObj::_simpleDraw(CommandBuffer& buffer) {
    s32 count = m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_CollectType != element::COLLECT_COMBINE_ALBEDO &&
                                               e->m_RenderCategory == RENDER_CATEGORY_TRACING_PAPER; },
        [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
    if (count == 0) {
        return;
    }
    m_Layer = 1;
    _setSceneBuffer(buffer);
    _drawLayer(buffer);
    _drawLighting(buffer, 0);
    m_DrawCount += count;
}

/**
 * Draws the elements group by group, then those without a group. Draws them as one layer when no group has
 * elements.
 */
void TracingPaperObj::_groupDraw(CommandBuffer& buffer) {
    m_HasGroups = false;
    m_HasUngrouped = false;
    m_LastEmptyLayer = -1;
    bool first = true;
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        s32 count = m_ElementManager->pickup(
            [this](const element::Element* e) {
                if (e->m_CollectType == element::COLLECT_COMBINE_ALBEDO) {
                    return false;
                }
                bool isPaper = e->m_RenderCategory == RENDER_CATEGORY_TRACING_PAPER;
                s32 group = e->m_Owner.get<Shape>()->m_TracingPaperGroup;
                if (!isPaper) {
                    return false;
                }
                s32 layer = m_IsDebugLayer ? m_DebugLayer : m_Layer;
                bool matches = group == layer;
                if (group == -1) {
                    m_HasUngrouped = true;
                }
                return matches;
            },
            [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
        if (count == 0) {
            m_LastEmptyLayer = m_Layer;
            m_Layer++;
            continue;
        }
        m_HasGroups = true;
        if (first) {
            _setSceneBuffer(buffer);
        }
        _drawLayer(buffer);
        _drawLighting(buffer, m_Layer);
        first = false;
        m_Layer++;
        m_DrawCount += count;
    }
    if (!m_HasGroups) {
        _simpleDraw(buffer);
        return;
    }
    if (m_HasUngrouped) {
        s32 count = m_ElementManager->pickup(
            [](const element::Element* e) {
                if (e->m_CollectType == element::COLLECT_COMBINE_ALBEDO) {
                    return false;
                }
                Shape* shape = e->m_Owner.get<Shape>();
                s32 group = shape->m_TracingPaperGroup;
                return e->m_RenderCategory == RENDER_CATEGORY_TRACING_PAPER && group == -1;
            },
            [](const element::Element* a, const element::Element* b) { return a->m_Depth < b->m_Depth; });
        if (first) {
            _setSceneBuffer(buffer);
        }
        _drawLayer(buffer);
        _drawLighting(buffer, 0);
        m_DrawCount += count;
    }
}

/**
 * Draws the tracing paper models collected this frame, in groups when the object uses them. When more was
 * drawn than in the last frame, the groups are worked out again.
 */
void TracingPaperObj::draw(CommandBuffer& buffer) {
    s32 lastCount = m_DrawCount;
    m_DrawCount = 0;
    if (m_Models.empty()) {
        return;
    }
    if (m_IsDirty) {
        m_Manager->m_UpdateFlags &= ~UPDATE_CULLS_MODELS;
    }
    util::Collect(m_Models, m_ElementManager.get(), COLLECT_TYPE_DEFAULT, true);
    m_Layer = 0;
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    if (m_UsesGroups) {
        _groupDraw(buffer);
    } else {
        _simpleDraw(buffer);
    }
    if (m_IsDirty) {
        m_Manager->m_UpdateFlags |= UPDATE_CULLS_MODELS;
        m_IsDirty = false;
        m_IsSimple = !m_HasGroups;
        m_IsMixed = m_HasGroups && m_HasUngrouped;
    }
    if (m_DrawCount > lastCount) {
        m_IsDirty = true;
    } else if (m_DrawCount < lastCount) {
        m_DrawCount = lastCount;
    }
}

TracingPaperObj::TracingPaperObj(Manager& manager)
    : ScreenSpaceObj(manager, InitArg(util::BLEND_MODE_OPAQUE)) {
    element::Manager::InitArg arg;
    arg.m_IsParallel = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "TracingPaperObj";
    m_ElementManager.reset(new element::Manager(arg));
    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_SceneBuffer.initialize(memory, sizeof(SceneConstants));
    m_SceneBuffer.clear<SceneConstants>();
    m_Finalizer += &m_SceneBuffer;
    for (s32 i = 0; i < LAYER_COUNT; i++) {
        m_LayerBuffers[i].m_Buffer.initialize(memory, sizeof(LayerConstants));
        m_LayerBuffers[i].m_Buffer.clear<LayerConstants>();
        m_Finalizer += &m_LayerBuffers[i].m_Buffer;
    }
    m_AlbedoMulColor = {{1.0f, 1.0f, 1.0f, 0.0f}};
    m_LayerAlphaScale = 1.0f;
    m_MaxLayerAlpha = 1.0f;
    m_IsVisible = true;
    m_AlphaTestThreshold = 0.5f;
    m_Lights[LIGHT_FRONT].m_Intensity = 1.0f;
    m_Lights[LIGHT_BACK].m_Intensity = 1.0f;
    m_UsesGroups = true;
    m_UsesLighting = true;
    m_IsDirty = true;
    m_LayerBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_LayerShader = std::make_shared<Shader>("layerd_tracing_paper", "write_layer");
    m_LayerShader->selectProgram();
    _initializeState();
}

/** Builds the sampler and the pipeline states. */
void TracingPaperObj::_initializeState() {
    {
        std::function<void(nn::gfx::SamplerInfo&)> setup = [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(static_cast<nn::gfx::FilterMode>(0x2a));
            info.SetAddressU(static_cast<nn::gfx::TextureAddressMode>(3));
            info.SetAddressV(static_cast<nn::gfx::TextureAddressMode>(3));
            info.SetAddressW(static_cast<nn::gfx::TextureAddressMode>(3));
        };
        m_Sampler.initialize(setup);
        m_Finalizer += &m_Sampler;
    }
    // FAKE: FAKE_VALUE has no effect; the states' addresses are computed again after it.
    TracingPaperObj* self = this;
    FAKE_VALUE(self);
    FAKE_VALUE(self);
    InitializeBlendTarget(&m_LayerBlend, [](nn::gfx::BlendTargetStateInfo& target) {
        target.SetBlendEnabled(true);
        target.SetColorBlendFunction(nn::gfx::BlendFunction_ReverseSubtract);
        target.SetSourceColorBlendFactor(nn::gfx::BlendFactor_OneMinusDestinationAlpha);
        target.SetDestinationColorBlendFactor(nn::gfx::BlendFactor_One);
        target.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_Zero);
        target.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_OneMinusSourceAlpha);
        target.SetAlphaBlendFunction(nn::gfx::BlendFunction_Add);
        target.SetChannelMask(nn::gfx::ChannelMask_All);
    });
    util::InitializeBlendState(&self->m_LightingBlend, util::BLEND_MODE_ALPHA, 1, nn::gfx::ChannelMask_All,
                               false, &m_Finalizer);
    util::InitializeDepthStencilState(
        &self->m_LayerDepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
            info.SetDepthTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Never);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
}

TracingPaperObj::~TracingPaperObj() {
    m_Finalizer.finalize();
    util::FinalizeBlendState(&m_LayerBlend);
}

/** EVENT_RESET_SCRIPT_SETTINGS asks for a new drawing; only EVENT_RESIZE is reported as handled. */
bool TracingPaperObj::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        m_DrawCount = 0;
        m_IsDirty = true;
    }
    return event == Renderer::EVENT_RESIZE;
}

/** Exchanges the "layerLighting" parameters with `archive`. */
void TracingPaperObj::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("layerLighting");
    if (exchangeVisible(archive)) {
        Light& front = m_Lights[LIGHT_FRONT];
        archive.exchange("frontLight", &front.m_Color, front.m_Color);
        archive.exchange("frontLightIntensity", &front.m_Intensity, front.m_Intensity);
        archive.exchange("absorption", &front.m_Absorption, front.m_Absorption);
        archive.exchange("frontLightAttenFactor1", &front.m_AttenFactor[0], front.m_AttenFactor[0]);
        archive.exchange("frontLightAttenFactor2", &front.m_AttenFactor[1], front.m_AttenFactor[1]);
        archive.exchange("frontLightAttenFactor3", &front.m_AttenFactor[2], front.m_AttenFactor[2]);
        archive.exchange("frontLightEnable", &front.m_Enable, front.m_Enable);
        Light& back = m_Lights[LIGHT_BACK];
        archive.exchange("backLight", &back.m_Color, back.m_Color);
        archive.exchange("backLightIntensity", &back.m_Intensity, back.m_Intensity);
        archive.exchange("absorptionPower", &back.m_Absorption, back.m_Absorption);
        archive.exchange("backLightAttenFactor1", &back.m_AttenFactor[0], back.m_AttenFactor[0]);
        archive.exchange("backLightAttenFactor2", &back.m_AttenFactor[1], back.m_AttenFactor[1]);
        archive.exchange("backLightAttenFactor3", &back.m_AttenFactor[2], back.m_AttenFactor[2]);
        archive.exchange("backLightEnable", &back.m_Enable, back.m_Enable);
        // FAKE: the lights are counted apart from the index in the names.
        size_t lightIndex = 0;
        for (s32 i = 0; i < ADD_LIGHT_COUNT; i++) {
            Light& light = m_Lights[LIGHT_COUNT + lightIndex];
            archive.exchange(IndexedName("addLight_", i).c_str(), &light.m_Color, light.m_Color);
            archive.exchange(IndexedName("addLightIntensity_", i).c_str(), &light.m_Intensity,
                             light.m_Intensity);
            archive.exchange(IndexedName("addLightOffset_", i).c_str(), &light.m_Absorption,
                             light.m_Absorption);
            archive.exchange(IndexedName("addLightFactor1_", i).c_str(), &light.m_AttenFactor[0],
                             light.m_AttenFactor[0]);
            archive.exchange(IndexedName("addLightFactor2_", i).c_str(), &light.m_AttenFactor[1],
                             light.m_AttenFactor[1]);
            archive.exchange(IndexedName("addLightFactor3_", i).c_str(), &light.m_AttenFactor[2],
                             light.m_AttenFactor[2]);
            archive.exchange(IndexedName("addLightEnable_", i).c_str(), &light.m_Enable,
                             light.m_Enable);
            lightIndex++;
        }
        archive.exchange("maxLayerAlpha", &m_MaxLayerAlpha, m_MaxLayerAlpha);
        archive.exchange("layerAlphaScale", &m_LayerAlphaScale, m_LayerAlphaScale);
        archive.exchange("albedoMulColor", &m_AlbedoMulColor, m_AlbedoMulColor);
        archive.exchange("alphaTestThreshold", &m_AlphaTestThreshold, m_AlphaTestThreshold);
    }
    archive.popPrefix();
}

/** Draws the picked elements into the layer buffer. */
void TracingPaperObj::_drawLayer(CommandBuffer& buffer) {
    nn::gfx::ColorTargetView* target = m_LayerBuffer->m_Targets.get();
    nn::gfx::DepthStencilView* depth;
    {
        std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_FrameBuffer;
        depth = frameBuffer->getDepthBuffer()->m_Targets.get();
    }
    buffer.current().ClearColor(target, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetRenderTargets(1, &target, depth);
    m_Manager->setScreenViewport(buffer);
    buffer.current().SetBlendState(&m_LayerBlend);
    buffer.current().SetDepthStencilState(&m_LayerDepthStencil);
    _setShader(m_LayerShader);
    m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
    for (ModelObj* model : m_Models) {
        TracingPaperComponent* component = FindComponent<TracingPaperComponent>(model);
        if (component != nullptr) {
            component->m_Shader.reset();
        }
    }
}

/** Lights the layer buffer with the constants of `layer`. */
void TracingPaperObj::_drawLighting(CommandBuffer& buffer, s32 layer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    {
        std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_FrameBuffer;
        frameBuffer->setRenderTarget(buffer, 0);
    }
    {
        std::shared_ptr<FrameBuffer> frameBuffer = m_Manager->m_FrameBuffer;
        frameBuffer->setViewport(buffer);
    }
    buffer.current().SetBlendState(&m_LightingBlend);
    buffer.current().SetTextureAndSampler(4, nn::gfx::ShaderStage_Pixel, m_LayerBuffer->getSlot(), m_Sampler.m_Slot);
    UniformBuffer& constants = m_LayerBuffers[layer].m_Buffer;
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address = constants.gpuAddress();
    buffer.m_Buffers[current].SetConstantBuffer(12, nn::gfx::ShaderStage_Pixel, address, constants.m_Size);
    m_ElementManager->drawPicked(buffer, element::KEEP_BLEND, MODEL_SHADER_AUTO);
}

/** Gives the tracing paper component of every model the shader. */
void TracingPaperObj::_setShader(std::shared_ptr<Shader> shader) {
    for (ModelObj* model : m_Models) {
        TracingPaperComponent* component = FindComponent<TracingPaperComponent>(model);
        if (component != nullptr) {
            component->setShader(shader);
        }
    }
}

/** Nothing to wait for: the caller may delete the object at once. */
bool TracingPaperObj::destroy() {
    return true;
}

namespace {

/** The sRGB `value` made linear. */
f32 SrgbToLinear(f32 value) {
    if (value <= 0.04045f) {
        return value / 12.92f;
    }
    return powf((value + 0.055f) / 1.055f, 2.4f);
}

/** Writes `light` (lit along `direction`) as light `index` of `constants`. */
void SetSceneLight(TracingPaperObj::SceneConstants* constants, s32 index, const TracingPaperObj::Light& light,
                   f32 x, f32 y, f32 z) {
    f32 intensity = light.m_Enable ? light.m_Intensity : 0.0f;
    f32 red = light.m_Color._v[0];
    f32 green = light.m_Color._v[1];
    f32 blue = light.m_Color._v[2];
    constants->m_LightColors[index][0] = red;
    constants->m_LightColors[index][1] = green;
    constants->m_LightColors[index][2] = blue;
    constants->m_LightColors[index][3] = intensity;
    constants->m_LightDirections[index][0] = x;
    constants->m_LightDirections[index][1] = y;
    constants->m_LightDirections[index][2] = z;
    constants->m_LightDirections[index][3] = 0.0f;
    f32 atten0 = light.m_AttenFactor[0];
    f32 atten1 = light.m_AttenFactor[1];
    f32 atten2 = light.m_AttenFactor[2];
    constants->m_LightAttens[index][0] = atten0;
    constants->m_LightAttens[index][1] = atten1;
    constants->m_LightAttens[index][2] = atten2;
    constants->m_LightAttens[index][3] = 0.0f;
}

/** The corners of the cube from -1 to 1: around the front face (z 1), then around the back face. */
const f32 BOX_CORNERS[8][3] = {
    {-1.0f, 1.0f, 1.0f},
    {-1.0f, -1.0f, 1.0f},
    {1.0f, -1.0f, 1.0f},
    {1.0f, 1.0f, 1.0f},
    {-1.0f, 1.0f, -1.0f},
    {-1.0f, -1.0f, -1.0f},
    {1.0f, -1.0f, -1.0f},
    {1.0f, 1.0f, -1.0f},
};

/** The corners of `box`: the cube scaled by the half size, unrotated, moved to the middle. */
inline void CalcBoxCorners(nn::util::Vector3fType corners[8], const nn::g3d::Aabb& box) {
    using namespace nn::util::neon;
    float32x4_t center = vmulq_n_f32(vaddq_f32(box.min._v, box.max._v), 0.5f);
    uint32x4_t half = vreinterpretq_u32_f32(vsubq_f32(box.max._v, center));
    const uint32x4_t maskX = {0xffffffff, 0, 0, 0};
    const uint32x4_t maskY = {0, 0xffffffff, 0, 0};
    const uint32x4_t maskZ = {0, 0, 0xffffffff, 0};
    float32x4x4_t scale;
    scale.val[0] = vreinterpretq_f32_u32(vandq_u32(half, maskX));
    scale.val[1] = vreinterpretq_f32_u32(vandq_u32(half, maskY));
    scale.val[2] = vreinterpretq_f32_u32(vandq_u32(half, maskZ));
    scale.val[3] = VectorZero();
    float32x4x4_t placement;
    placement.val[0] = VectorSet(1.0f, 0.0f, 0.0f);
    placement.val[1] = VectorSet(0.0f, 1.0f, 0.0f);
    placement.val[2] = VectorSet(0.0f, 0.0f, 1.0f);
    placement.val[3] = center;
    float32x4x4_t world = MatrixMultiply4x3(scale, placement);
    for (s32 i = 0; i < 8; i++) {
        corners[i]._v = VectorTransform(VectorSet(BOX_CORNERS[i][0], BOX_CORNERS[i][1], BOX_CORNERS[i][2]), world);
    }
}

/** The middle of a face, between its opposite corners `a` and `b`, moved by `offset` along `direction`. */
inline float32x4_t CalcLightPosition(const nn::util::Vector3fType& a, const nn::util::Vector3fType& b,
                                     float32x4_t direction, f32 offset) {
    float32x4_t middle = vmulq_n_f32(vaddq_f32(a._v, b._v), 0.5f);
    return vaddq_f32(middle, vmulq_n_f32(direction, offset));
}

/** Writes light position `index` of `constants`. */
inline void SetLightPosition(TracingPaperObj::LayerConstants* constants, s32 index,
                             float32x4_t position) {
    nn::util::Vector3fType vector = {position};
    nn::util::VectorStore(&constants->m_LightPositions[index].m_Position, vector);
    constants->m_LightPositions[index].m_W = 1.0f;
}

}  // namespace

/**
 * Collects the scene's visible tracing paper models and writes the constants of each paper layer: its lights
 * from the front, back, top and bottom.
 */
void TracingPaperObj::calc() {
    m_Models.erase(m_Models.begin(), m_Models.end());
    if (m_IsDirty) {
        m_Groups.clear();
    }
    const Light& addLight0 = m_Lights[LIGHT_COUNT + 0];
    const Light& addLight1 = m_Lights[LIGHT_COUNT + 1];
    s32 mode;
    if ((addLight0.m_Enable && addLight0.m_Intensity > 0.0f) ||
        (addLight1.m_Enable && addLight1.m_Intensity > 0.0f)) {
        mode = 1;
    } else {
        mode = 0;
    }
    SceneObj* scene = m_Scene;
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        TracingPaperComponent* component = FindComponent<TracingPaperComponent>(model);
        if (component == nullptr) {
            continue;
        }
        component->m_Mode = mode;
        s32 layer = component->m_Layer;
        if (m_Groups.find(layer) == m_Groups.end()) {
            m_Groups[layer] = models::CalcViewArg();
            m_Groups[layer].reset();
        }
        if (m_IsDirty) {
            component->addLayerBounds(&m_Groups[layer]);
        }
        m_Models.push_back(model);
    }
    m_ElementManager->m_ViewMode = element::Manager::VIEW_MODE_ORTHOGRAPHIC;

    // The albedo colour is made linear before the buffer is mapped.
    f32 albedo[3] = {SrgbToLinear(m_AlbedoMulColor._v[0]), SrgbToLinear(m_AlbedoMulColor._v[1]),
                     SrgbToLinear(m_AlbedoMulColor._v[2])};
    SceneConstants* constants = m_SceneBuffer.map<SceneConstants>();
    f32 threshold = m_AlphaTestThreshold;
    constants->m_AlbedoMulColor[0] = albedo[0];
    constants->m_AlbedoMulColor[1] = albedo[1];
    constants->m_AlbedoMulColor[2] = albedo[2];
    constants->m_AlphaTestThreshold = threshold;
    SetSceneLight(constants, 0, m_Lights[LIGHT_FRONT], 0.0f, 0.0f, -1.0f);
    SetSceneLight(constants, 1, m_Lights[LIGHT_BACK], 0.0f, 0.0f, 1.0f);
    SetSceneLight(constants, 2, m_Lights[LIGHT_COUNT + 0], 0.0f, -1.0f, 0.0f);
    SetSceneLight(constants, 3, m_Lights[LIGHT_COUNT + 1], 0.0f, 1.0f, 0.0f);
    constants->m_LayerAlphaScale = m_LayerAlphaScale;
    constants->m_MaxLayerAlpha = m_MaxLayerAlpha;
    m_SceneBuffer.unmap();

    s32 index = 0;
    for (auto group : m_Groups) {
        nn::util::Vector3fType corners[8];
        CalcBoxCorners(corners, group.second.m_Bounds);
        float32x4_t front = CalcLightPosition(corners[0], corners[2], nn::util::neon::VectorSet(0.0f, 0.0f, -1.0f),
                                              m_Lights[LIGHT_FRONT].m_Absorption);
        float32x4_t back = CalcLightPosition(corners[4], corners[6], nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f),
                                             m_Lights[LIGHT_BACK].m_Absorption);
        float32x4_t top = CalcLightPosition(corners[4], corners[3], nn::util::neon::VectorSet(0.0f, -1.0f, 0.0f),
                                            m_Lights[LIGHT_COUNT + 0].m_Absorption);
        float32x4_t bottom = CalcLightPosition(corners[5], corners[2], nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f),
                                               m_Lights[LIGHT_COUNT + 1].m_Absorption);
        UniformBuffer& buffer = m_LayerBuffers[index].m_Buffer;
        LayerConstants* layer = buffer.map<LayerConstants>();
        SetLightPosition(layer, 0, front);
        SetLightPosition(layer, 1, back);
        SetLightPosition(layer, 2, top);
        SetLightPosition(layer, 3, bottom);
        buffer.unmap();
        index++;
    }
}

}  // namespace gfx
