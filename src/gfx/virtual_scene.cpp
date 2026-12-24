// gfx::VirtualScene: draws the models with a gfx::VirtualRenderComponent into the monitor textures that the
// field's monitor models show.

#include "gfx/virtual_scene.h"

#include "fake.h"

#include <cmath>
#include <cstring>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/gaussian_filter.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "gfx/shape.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "gfx/util/texture.h"
#include "gfx/virtual_render_component.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MatrixPerspective.h"

namespace gfx {

VirtualScene::VirtualScene(Manager& manager)
    : SceneObj(manager), m_MonitorDepth(), reserved_8d8(), m_SourceScene(nullptr), m_SourceOrthoScene(nullptr), m_IsResolutionChanged(false), m_Bounds(), m_CameraType(1), m_CaptureRangeScale({{1.0f, 1.0f, 1.0f, 0.0f}}), m_CaptureRangeOffset(), m_FramedEye(), m_CameraPos(), m_IsBegun(false), m_EnablesPostEffect(false), m_UsesScreenAspect(true), reserved_ac8(), m_MonitorCount(1), m_BlurSamplingCount(8), m_BlurIntensity(2.5f), m_BlurBias(4.0f), m_ClearsAlphaZero(false) {
    m_UpdateMode = UPDATE_MODE_NONE;
    std::memcpy(&m_ViewProjMtx, &nn::util::MatrixRowMajor4x4f::ConstantIdentity, sizeof(m_ViewProjMtx));

    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();

    _initializeResource();

    m_BlurTexture.initialize(0x100, 0x100, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, nullptr,
                             [](nn::gfx::SamplerInfo& info) {
                                 info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                                 info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                             });
    m_GaussianFilter.reset(new GaussianFilter(manager));
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    util::InitializeDepthStencilState(
        &m_DepthStencil,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    {
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_Rasterizer;
    }
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_OPAQUE, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
}

VirtualScene::~VirtualScene() {}

/** Finalizes the monitors, the depth buffer and the constants, then the scene. */
bool VirtualScene::destroy() {
    for (s32 i = 0; i < MONITOR_COUNT; i++) {
        m_Monitors[i].finalize();
    }
    m_MonitorDepth->finalize();
    m_MonitorDepth.reset();
    m_BlurTexture.finalize();
    m_Constants.finalize();
    m_Finalizer.finalize();
    if (!m_Models.empty()) {
        m_Models.clear();
    }
    SceneObj::destroy();
    m_IsBegun = false;
    return false;
}

/**
 * The aspect of the screen of the first monitor model of `scene`: its rigid shape's box, width over height
 * (or the other sides when that is not positive); 0 without one.
 */
static f32 FindMonitorAspect(SceneObj* scene) {
    for (auto& model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        ReplaceAlbedoComponent* albedo = FindComponent<ReplaceAlbedoComponent>(model);
        if (albedo == nullptr || albedo->m_State != 0) {
            continue;
        }
        s32 shapeIndex = albedo->m_ShapeIndex;
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
        const nn::g3d::ShapeObj* shape = g3dModel->GetShape(shapeIndex);
        models::DefaultObj* defaultObj = dynamic_cast<models::DefaultObj*>(model);
        if (defaultObj == nullptr) {
            continue;
        }
        Shape* shapeEx = shapeIndex < 0 ? nullptr : defaultObj->m_Shapes[static_cast<u32>(shapeIndex)];
        if (!shape->IsRigidBody()) {
            continue;
        }
        const nn::g3d::Aabb* subMeshBoxes = shape->GetSubMeshBoundingArray();
        nn::g3d::Aabb box;
        box.min = subMeshBoxes[0].min;
        box.max = subMeshBoxes[0].max;
        box.min._v = vaddq_f32(shapeEx->m_BoundsOffset._v, box.min._v);
        box.max._v = vaddq_f32(shapeEx->m_BoundsOffset._v, box.max._v);
        for (s32 i = 1; i < shape->GetSubMeshCount(); i++) {
            box.Merge(box, subMeshBoxes[i]);
        }
        float32x4_t center = vmulq_f32(vaddq_f32(box.min._v, box.max._v), vdupq_n_f32(-0.5f));
        float32x4_t half = vaddq_f32(box.max._v, center);
        f32 halfX = vgetq_lane_f32(half, 0);
        f32 halfY = vgetq_lane_f32(half, 1);
        f32 halfZ = vgetq_lane_f32(half, 2);
        f32 aspect = halfX / halfY;
        if (aspect <= 0.0f) {
            aspect = halfZ / halfY;
            if (aspect <= 0.0f) {
                aspect = halfX / halfZ;
            }
        }
        return aspect;
    }
    return 0.0f;
}

/** The vector (x, y, z, 0) of a Float3. */
static inline float32x4_t LoadFloat3(const nn::util::Float3& value) {
    u32 z;
    std::memcpy(&z, &value.z, sizeof(z));
    return vcombine_f32(vld1_f32(&value.x), vcreate_f32(static_cast<u64>(z)));
}

/**
 * Moves the eye to `eye`; the target follows across the view plane (the part of the move off the view axis).
 */
static inline void MoveEye(VirtualScene* scene, const nn::util::Vector3fType& eye) {
    float32x4_t current = LoadFloat3(scene->m_CameraParam.m_Eye);
    float32x4_t delta = vsubq_f32(eye._v, current);
    f32 depth = vget_lane_f32(nn::util::neon::VectorDot(delta, nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f)), 0);
    nn::util::VectorStore(&scene->m_CameraParam.m_Eye, eye);
    float32x4_t move = vaddq_f32(delta, vmulq_n_f32(nn::util::neon::VectorSet(-0.0f, -0.0f, -1.0f), depth));
    nn::util::Vector3fType at;
    at._v = vaddq_f32(move, LoadFloat3(scene->m_CameraParam.m_At));
    nn::util::VectorStore(&scene->m_CameraParam.m_At, at);
}

/** Has the elements viewed through the camera's matrices. */
static inline void SetElementCamera(element::Manager* elements, const Camera* camera) {
    elements->m_ViewMode = element::Manager::VIEW_MODE_MATRIX;
    if (camera != nullptr) {
        nn::util::MatrixRowMajor4x4fType viewProj;
        viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
        nn::util::MatrixStore(&elements->m_ViewProjMtx, viewProj);
    }
}

/** Has the elements viewed from `eye`. */
static inline void SetElementEye(element::Manager* elements, float32x4_t eye) {
    elements->m_ViewMode = element::Manager::VIEW_MODE_EYE;
    elements->m_Eye._v = eye;
}

/** The box around the models' virtual render boxes. */
static inline nn::g3d::Aabb CalcBounds(const std::vector<ModelObj*>& models) {
    nn::g3d::Aabb bounds;
    size_t count = models.size();
    for (size_t i = 0; i < count; i++) {
        VirtualRenderComponent* component = FindComponent<VirtualRenderComponent>(models[i]);
        if (component == nullptr) {
            continue;
        }
        nn::g3d::Aabb box = component->calcBounds();
        if (i == 0) {
            bounds = box;
        } else {
            bounds.Merge(bounds, box);
        }
    }
    return bounds;
}

/** Collects the models with a virtual render component, frames the camera and refills the constants. */
void VirtualScene::calc() {
    if (!m_Models.empty()) {
        m_Models.clear();
    }
    if (!m_IsBegun) {
        return;
    }

    // The blur's weights.
    s32 count = m_BlurSamplingCount;
    f32 intensity = m_BlurIntensity;
    f32 bias = m_BlurBias;
    GaussianFilter* filter = m_GaussianFilter.get();
    for (s32 i = 0; i < GaussianFilter::WEIGHT_COUNT; i++) {
        filter->m_Weights[i] = 0.0f;
    }
    filter->m_Spread = count;
    filter->m_Intensity = intensity;
    filter->m_Bias = bias;
    if (count > 0) {
        f32 total = 0.0f;
        for (s32 i = 0; i < count; i++) {
            f32 weight = std::exp(static_cast<f32>(static_cast<f32>(i * i) * -0.5 / filter->m_Bias));
            filter->m_Weights[i] = weight;
            total += i != 0 ? weight + weight : weight;
        }
        f32 scale = 1.0f / total;
        for (s32 i = 0; i < count; i++) {
            filter->m_Weights[i] *= scale;
        }
    }
    m_GaussianFilter->updateParams(static_cast<f32>(m_BlurTexture.m_Width),
                                   static_cast<f32>(m_BlurTexture.m_Height));

    // The models to draw: those of the source scene with a virtual render component.
    SceneObj* source = m_CameraType == CAMERA_ORTHO ? m_SourceOrthoScene : m_SourceScene;
    source->waitUpdateTask();
    for (ModelObj* const& model : source->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        VirtualRenderComponent* component = FindComponent<VirtualRenderComponent>(model);
        if (component == nullptr) {
            continue;
        }
        component->m_Enable = m_CameraType != CAMERA_ORTHO;
        m_Models.push_back(model);
    }
    if (m_Models.empty()) {
        return;
    }

    if (m_CameraType != CAMERA_KEEP) {
        if (m_UsesScreenAspect) {
            SceneObj* scene = m_SourceScene;
            scene->waitUpdateTask();
            m_CameraParam.m_Aspect = FindMonitorAspect(scene);
        }
        switch (m_CameraType) {
        case CAMERA_FRAME: {
            // Frame the models' boxes from +z.
            nn::g3d::Aabb bounds = CalcBounds(m_Models);
            float32x4_t boundsMin = bounds.min._v;
            float32x4_t boundsMax = bounds.max._v;
            m_Bounds.m_Min._v = nn::util::neon::VectorSet(vgetq_lane_f32(boundsMin, 0), vgetq_lane_f32(boundsMin, 1),
                                                          vgetq_lane_f32(boundsMin, 2));
            m_Bounds.m_Max._v = nn::util::neon::VectorSet(vgetq_lane_f32(boundsMax, 0), vgetq_lane_f32(boundsMax, 1),
                                                          vgetq_lane_f32(boundsMax, 2));
            m_Bounds.m_Dir = nn::util::Vector3f::ConstantZero;
            nn::util::Vector3fType center;
            center._v = vmulq_f32(vaddq_f32(m_Bounds.m_Max._v, m_Bounds.m_Min._v), vdupq_n_f32(0.5f));
            f32 length = nn::util::neon::VectorLength(vsubq_f32(m_Bounds.m_Max._v, center._v));
            // The eye looks down -z at the center.
            f32 lengthSquared;
            float32x4_t dir =
                nn::util::neon::VectorNormalize(&lengthSquared, nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f));
            f32 angle = m_CameraParam.m_Aspect >= 1.0f ? m_CameraParam.m_Fovy
                                                       : m_CameraParam.m_Aspect * m_CameraParam.m_Fovy;
            f32 sine = std::sin(angle);
            float32x4_t offset = vmulq_f32(vaddq_f32(m_Bounds.m_Min._v, m_Bounds.m_Max._v), vdupq_n_f32(0.5f));
            float32x4_t extent = vsubq_f32(m_Bounds.m_Max._v, offset);
            f32 distance = length / sine;
            // FAKE: FAKE_BARRIER has no effect; it decides which value is kept on the stack.
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            FAKE_BARRIER();
            m_CaptureRangeOffset._v = offset;
            m_CameraParam.m_At = {vgetq_lane_f32(center._v, 0), vgetq_lane_f32(center._v, 1),
                                  vgetq_lane_f32(center._v, 2)};
            float32x4_t back = vmulq_n_f32(dir, distance);
            f32 scaleY = vgetq_lane_f32(extent, 1) * 2.0f;
            f32 scaleZ = vgetq_lane_f32(extent, 2) * 2.0f;
            f32 scaleX = vgetq_lane_f32(extent, 0) * 2.0f;
            nn::util::Vector3fType eye;
            eye._v = vaddq_f32(center._v, back);
            float32x4_t scale = nn::util::neon::VectorSet(scaleX, scaleY, scaleZ);
            m_CameraParam.m_Eye = {vgetq_lane_f32(eye._v, 0), vgetq_lane_f32(eye._v, 1), vgetq_lane_f32(eye._v, 2)};
            m_FramedEye._v =
                nn::util::neon::VectorSet(m_CameraParam.m_Eye.x, m_CameraParam.m_Eye.y, m_CameraParam.m_Eye.z);
            m_CaptureRangeScale._v = scale;
            break;
        }
        case CAMERA_FRAMED:
            MoveEye(this, m_FramedEye);
            break;
        case CAMERA_PERSPECTIVE:
            MoveEye(this, m_CameraPos);
            break;
        case CAMERA_ORTHO:
            m_CameraParam.m_Up = {0.0f, 1.0f, 0.0f};
            m_CameraParam.m_At = {0.0f, 0.0f, 0.0f};
            m_CameraParam.m_Eye = {0.0f, 0.0f, 1000.0f};
            break;
        default:
            break;
        }
    }

    // The view and the projection.
    float32x4_t up = LoadFloat3(m_CameraParam.m_Up);
    float32x4_t at = LoadFloat3(m_CameraParam.m_At);
    float32x4_t eye = LoadFloat3(m_CameraParam.m_Eye);
    math::Mtx43 view;
    nn::util::neon::MatrixLookAtRightHanded(&view._m, eye, at, up);
    math::Mtx44 proj;
    nn::util::neon::MatrixPerspectiveFieldOfViewRightHanded(&proj._m, m_CameraParam.m_Fovy, m_CameraParam.m_Aspect,
                                                            m_CameraParam.m_Near, m_CameraParam.m_Far);
    nn::util::MatrixRowMajor4x4fType viewProj;
    viewProj._m = nn::util::neon::MatrixMultiply4x3(view._m, proj._m);
    nn::util::MatrixStore(&m_ViewProjMtx, viewProj);

    Constants* constants = m_Constants.map<Constants>();
    constants->m_Eye = m_CameraParam.m_Eye;
    nn::util::MatrixRowMajor4x4fType stored;
    for (s32 row = 0; row < 4; row++) {
        stored._m.val[row] = vld1q_f32(m_ViewProjMtx.m[row]);
    }
    nn::util::MatrixStore(&constants->m_ViewProj, stored);
    m_Constants.unmap();

    // Show each monitor's texture on the monitor models of the source scene.
    SceneObj* scene = m_SourceScene;
    scene->waitUpdateTask();
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        ReplaceAlbedoComponent* albedo = FindComponent<ReplaceAlbedoComponent>(model);
        if (albedo == nullptr || albedo->m_State != 0) {
            continue;
        }
        MonitorComponent* monitor = FindComponent<MonitorComponent>(model);
        if (monitor == nullptr) {
            continue;
        }
        util::TextureSet& texture = m_Monitors[monitor->m_MonitorId];
        nn::g3d::TextureRef ref;
        ref.pTextureView = texture.m_Texture->m_Views.get();
        ref.descriptorSlot = texture.m_TextureSlot;
        albedo->setTexture(ref);
        monitor->m_TargetUi = m_CameraType == CAMERA_ORTHO;
    }

    // The element manager's view.
    element::Manager* elements = m_ElementManager.get();
    if (m_CameraType == CAMERA_ORTHO) {
        elements->m_DepthTest = false;
        for (s32 i = 0; i < element::Manager::VARIANT_COUNT; i++) {
            nvnDepthStencilStateSetDepthTestEnable(elements->m_DepthStencilStates[i].GetNvnDepthStencilState(), false);
        }
        SetElementCamera(m_ElementManager.get(), m_Camera);
    } else {
        elements->m_DepthTest = true;
        for (s32 i = 0; i < element::Manager::VARIANT_COUNT; i++) {
            nvnDepthStencilStateSetDepthTestEnable(elements->m_DepthStencilStates[i].GetNvnDepthStencilState(), true);
        }
        float32x4_t elementEye = LoadFloat3(m_CameraParam.m_Eye);
        SetElementEye(m_ElementManager.get(), elementEye);
    }
}

/** Draws each monitor's models into its texture, blurred when m_EnablesPostEffect is set. */
void VirtualScene::draw(CommandBuffer& buffer) {
    if (!m_IsBegun || m_Models.empty()) {
        return;
    }
    m_Manager->m_UpdateFlags &= ~UPDATE_CULLS_MODELS;
    setRendererView();
    util::Collect(m_Models, m_ElementManager.get(), static_cast<CollectType>(m_Pass), true);
    m_Manager->m_UpdateFlags |= UPDATE_CULLS_MODELS;

    if (m_CameraType == CAMERA_ORTHO) {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    } else {
        nn::gfx::GpuAddress address;
        s32 current = buffer.m_Current;
        m_Constants.getGpuAddress(&address);
        buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(Constants));
        buffer.m_Buffers[current].SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, sizeof(Constants));
    }

    for (s32 i = 0; i < m_MonitorCount; i++) {
        util::TextureSet& monitor = m_Monitors[i];
        const nn::gfx::ColorTargetView* target = monitor.m_Texture->m_Targets.get();
        nn::gfx::DepthStencilView* depth = m_MonitorDepth->m_Targets.get();
        f32 alpha = m_ClearsAlphaZero ? 0.0f : 1.0f;
        buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(target), 0.0f, 0.0f, 0.0f, alpha, nullptr);
        buffer.current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
        buffer.current().SetRenderTargets(1, &target, depth);
        m_Manager->setViewport(buffer, static_cast<f32>(m_Monitors[0].m_Width),
                               static_cast<f32>(m_Monitors[0].m_Height));

        s32 picked;
        if (m_CameraType == CAMERA_ORTHO) {
            picked = m_ElementManager->pickup(
                element::MakeFilter([this, i](const element::Element* e) {
                    VirtualRenderComponent* component = e->m_Owner.get<VirtualRenderComponent>();
                    if (component == nullptr) {
                        return false;
                    }
                    bool onMonitor = component->m_TargetMonitorId == i;
                    bool inMask = (e->m_CollectType & m_CollectMask) != 0;
                    return inMask && onMonitor;
                }),
                element::Manager::PICKUP_SORTED);
        } else {
            picked = m_ElementManager->pickup(
                element::MakeFilter([this, i](const element::Element* e) {
                    VirtualRenderComponent* component = e->m_Owner.get<VirtualRenderComponent>();
                    if (component == nullptr) {
                        return false;
                    }
                    bool onMonitor = component->m_TargetMonitorId == i;
                    bool inMask = (e->m_CollectType & m_CollectMask) != 0;
                    return inMask && onMonitor;
                }),
                element::MakeCompare([](const element::Element* a, const element::Element* b) {
                    // The opaque elements first, front to back, then the blended ones back to
                    // front.
                    u32 rankA = a->getBlendRank();
                    u32 rankB = b->getBlendRank();
                    if (rankA < rankB) {
                        return true;
                    }
                    if (rankA > rankB) {
                        return false;
                    }
                    if (rankA == 0) {
                        return a->m_Depth < b->m_Depth;
                    }
                    return a->m_Depth > b->m_Depth;
                }));
        }
        if (picked <= 0) {
            continue;
        }
        m_Renderer->clearDrawCache();
        m_ElementManager->drawPicked(buffer, 0, MODEL_SHADER_AUTO);
        if (!m_EnablesPostEffect) {
            continue;
        }
        // Blur the monitor: copy it into the blur texture, blur across and back, copy it back.
        util::DrawFullScreen(buffer, monitor.m_Texture.get(), m_BlurTexture.m_Texture.get(), m_Sampler,
                             [this](CommandBuffer& buffer, nn::gfx::ColorTargetView* target) {
                                 buffer.current().ClearColor(target, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
                                 nn::g3d::ResShaderProgram* program = m_CopyShader->m_Program;
                                 program->Load(&buffer.current());
                                 buffer.current().SetDepthStencilState(&m_DepthStencil);
                                 buffer.current().SetRasterizerState(&m_Rasterizer);
                             });
        util::DrawFullScreen(buffer, m_BlurTexture.m_Texture.get(), monitor.m_Texture.get(), m_Sampler,
                             [this](CommandBuffer& buffer, nn::gfx::ColorTargetView* target) {
                                 buffer.current().ClearColor(target, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
                                 m_GaussianFilter->loadProgram(buffer, 0, 0, false, false, false);
                                 GaussianFilter* filter = m_GaussianFilter.get();
                                 {
                                     s32 current = buffer.m_Current;
                                     const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                                     buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                                 filter->m_ParamBuffer.m_Size);
                                 }
                                 {
                                     s32 current = buffer.m_Current;
                                     const nn::gfx::GpuAddress& address = filter->m_ParamBuffer.gpuAddress();
                                     buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                                 filter->m_ParamBuffer.m_Size);
                                 }
                             });
        util::DrawFullScreen(buffer, monitor.m_Texture.get(), m_BlurTexture.m_Texture.get(), m_Sampler,
                             [this](CommandBuffer& buffer, nn::gfx::ColorTargetView* target) {
                                 m_GaussianFilter->loadProgram(buffer, 0, 1, false, false, false);
                                 GaussianFilter* filter = m_GaussianFilter.get();
                                 {
                                     s32 current = buffer.m_Current;
                                     const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                                     buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                                 filter->m_LateParamBuffer.m_Size);
                                 }
                                 {
                                     s32 current = buffer.m_Current;
                                     const nn::gfx::GpuAddress& address = filter->m_LateParamBuffer.gpuAddress();
                                     buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Compute,
                                                                                 address,
                                                                                 filter->m_LateParamBuffer.m_Size);
                                 }
                             });
        util::DrawFullScreen(buffer, m_BlurTexture.m_Texture.get(), monitor.m_Texture.get(), m_Sampler,
                             [this](CommandBuffer& buffer, nn::gfx::ColorTargetView* target) {
                                 buffer.current().ClearColor(target, 1.0f, 1.0f, 1.0f, 1.0f, nullptr);
                                 nn::g3d::ResShaderProgram* program = m_CopyShader->m_Program;
                                 program->Load(&buffer.current());
                             });
    }
    m_ElementManager->m_ElementCount = 0;
}

/** Sets the camera's defaults and makes the monitors' textures and their depth buffer. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) void VirtualScene::_initializeResource() {
    m_CameraParam.m_Up.x = 0.0f;
    m_CameraParam.m_Up.y = 1.0f;
    m_CameraParam.m_Up.z = 0.0f;
    m_CameraParam.m_Eye.x = 0.0f;
    m_CameraParam.m_Eye.y = 0.0f;
    m_CameraParam.m_Eye.z = -1.0f;
    m_CameraParam.m_At.x = 0.0f;
    m_CameraParam.m_At.y = 0.0f;
    m_CameraParam.m_At.z = 0.0f;
    m_CameraParam.m_Fovy = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 25.0f;
    m_CameraParam.m_Aspect = 16.0f / 9.0f;
    m_CameraParam.m_Near = 1.0f;
    m_CameraParam.m_Far = 10000.0f;
    m_CameraParam.m_OrthoLeft = -960.0f;
    m_CameraParam.m_OrthoRight = 960.0f;
    m_CameraParam.m_OrthoBottom = -540.0f;
    m_CameraParam.m_OrthoTop = 540.0f;
    m_ResolutionType = 2;
    for (s32 i = 0; i < MONITOR_COUNT; i++) {
        m_Monitors[i].initialize(0x400, 0x400, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, nullptr,
                                 [](nn::gfx::SamplerInfo& info) {
                                     info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                                     info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                                 });
    }
    TextureInitArg arg;
    arg.m_Width = 0x400;
    arg.m_Height = 0x400;
    arg.m_Depth = 1;
    Manager* manager = m_Manager;
    arg.m_MultisampleCount = 1;
    arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
    arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
    arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_DepthStencil;
    arg.m_Format = nn::gfx::ImageFormat_D16_Unorm;
    arg.m_ArrayLength = 1;
    m_MonitorDepth.reset(new DepthBuffer(manager));
    DepthBuffer* depth = m_MonitorDepth.get();
    depth->initialize(arg);
    depth->createTargets(arg.m_ArrayLength);
}

/** Nothing to collect. */
void VirtualScene::prepareDraw() {}

/** EVENT_RESET_SCRIPT_SETTINGS makes the camera use the screen's aspect. */
bool VirtualScene::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        m_UsesScreenAspect = true;
    }
    return event == Renderer::EVENT_RESET_SCRIPT_SETTINGS;
}

/** Exchanges the "virtual_scene" parameters with `archive`. */
void VirtualScene::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("virtual_scene");
    archive.exchange("captureRangeScale", &m_CaptureRangeScale, m_CaptureRangeScale);
    archive.exchange("captureRangeOffset", &m_CaptureRangeOffset, m_CaptureRangeOffset);
    archive.exchange("enablePostEffect", &m_EnablesPostEffect, m_EnablesPostEffect);
    archive.exchange("blurSamplingCount", &m_BlurSamplingCount, m_BlurSamplingCount);
    archive.exchange("blurIntensity", &m_BlurIntensity, m_BlurIntensity);
    archive.exchange("blurBias", &m_BlurBias, m_BlurBias);
    archive.popPrefix();
}

}  // namespace gfx
