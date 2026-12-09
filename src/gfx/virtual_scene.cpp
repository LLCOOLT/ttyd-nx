// gfx::VirtualScene.

#include "gfx/virtual_scene.h"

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

namespace gfx {

// 0x71009da8c0
VirtualScene::VirtualScene(Manager& manager) : SceneObj(manager) {
    m_BlurTexture.m_Width = 0;
    m_BlurTexture.m_Height = 0;
    m_ResolutionType = 2;
    m_SourceScene = nullptr;
    m_SourceOrthoScene = nullptr;
    m_CameraAspect = 16.0f / 9.0f;
    m_Near = 1.0f;
    m_Far = 1000.0f;
    m_OrthoLeft = -1.0f;
    m_OrthoTop = 1.0f;
    m_OrthoBottom = -1.0f;
    m_OrthoRight = 1.0f;
    m_IsResolutionChanged = false;
    m_CameraType = 1;
    m_CaptureRangeScale = {{1.0f, 1.0f, 1.0f, 0.0f}};
    m_CaptureRangeOffset = {{0.0f, 0.0f, 0.0f, 0.0f}};
    m_FramedEye = {{0.0f, 0.0f, 0.0f, 0.0f}};
    m_CameraPos = {{0.0f, 0.0f, 0.0f, 0.0f}};
    m_IsBegun = false;
    m_EnablesPostEffect = false;
    m_UsesScreenAspect = true;
    m_MonitorCount = 1;
    m_BlurSamplingCount = 8;
    m_BlurIntensity = 2.5f;
    m_BlurBias = 4.0f;
    m_ClearsAlphaZero = false;
    // nn::util's identity constant (ConstantIdentity in main).
    m_ViewProjMtx = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};

    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();

    _initializeResource();

    m_BlurTexture.initialize(0x100, 0x100, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, nullptr, nullptr,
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
        info.SetCullMode(nn::gfx::CullMode_None);
        info.SetDepthClipEnabled(false);
        info.SetScissorEnabled(true);
        m_Rasterizer.Initialize(&g_Manager->m_Device, info);
        m_Finalizer += &m_Rasterizer;
    }
    util::InitializeBlendState(&m_Blend, 0, 1, nn::gfx::ChannelMask_All, false, &m_Finalizer);
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); },
        &m_Finalizer);
}

// 0x71009dc8dc
VirtualScene::~VirtualScene() {}

// 0x71009db268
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

// The aspect of the screen of the first monitor model of `scene`: its rigid shape's box, width
// over height (or the other sides when that is not positive); 0 without one.
static f32 FindMonitorAspect(SceneObj* scene) {
    for (ModelObj* model : scene->m_Models) {
        if (model->isHidden()) {
            continue;
        }
        ReplaceAlbedoComponent* albedo = FindComponent<ReplaceAlbedoComponent>(model);
        if (albedo == nullptr || albedo->m_State != 0) {
            continue;
        }
        s32 shapeIndex = albedo->m_ShapeIndex;
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
        models::DefaultObj* defaultObj = dynamic_cast<models::DefaultObj*>(model);
        if (defaultObj == nullptr) {
            continue;
        }
        Shape* shapeEx = shapeIndex < 0 ? nullptr : defaultObj->m_Shapes[shapeIndex];
        const nn::g3d::ShapeObj* shape = g3dModel->GetShape(shapeIndex);
        if (!shape->IsRigidBody()) {
            continue;
        }
        const nn::g3d::Aabb* subMeshBoxes = shape->GetSubMeshBoundingArray();
        nn::g3d::Aabb box;
        box.min._v = vaddq_f32(shapeEx->m_BoundsOffset._v, subMeshBoxes[0].min._v);
        box.max._v = vaddq_f32(shapeEx->m_BoundsOffset._v, subMeshBoxes[0].max._v);
        for (s32 i = 1; i < shape->GetSubMeshCount(); i++) {
            box.Merge(box, subMeshBoxes[i]);
        }
        f32 halfX = vgetq_lane_f32(box.max._v, 0) + (vgetq_lane_f32(box.max._v, 0) + vgetq_lane_f32(box.min._v, 0)) * -0.5f;
        f32 halfY = vgetq_lane_f32(box.max._v, 1) + (vgetq_lane_f32(box.max._v, 1) + vgetq_lane_f32(box.min._v, 1)) * -0.5f;
        f32 halfZ = vgetq_lane_f32(box.max._v, 2) + (vgetq_lane_f32(box.max._v, 2) + vgetq_lane_f32(box.min._v, 2)) * -0.5f;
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

// 0x71009db3e0
void VirtualScene::calc() {
    if (!m_Models.empty()) {
        m_Models.clear();
    }
    if (!m_IsBegun) {
        return;
    }

    // The blur's weights (inlined from the filter).
    GaussianFilter* filter = m_GaussianFilter.get();
    s32 count = m_BlurSamplingCount;
    for (s32 i = 0; i < GaussianFilter::WEIGHT_COUNT; i++) {
        filter->m_Weights[i] = 0.0f;
    }
    filter->m_Spread = count;
    filter->m_Param3d0 = m_BlurIntensity;
    filter->m_Param3d4 = m_BlurBias;
    if (count > 0) {
        f32 total = 0.0f;
        for (s32 i = 0; i < count; i++) {
            f32 weight = std::exp(static_cast<f32>(i * i) * -0.5f / filter->m_Param3d4);
            filter->m_Weights[i] = weight;
            total += i != 0 ? weight + weight : weight;
        }
        f32 scale = 1.0f / total;
        for (s32 i = 0; i < count; i++) {
            filter->m_Weights[i] *= scale;
        }
    }
    filter->updateParams(static_cast<f32>(m_BlurTexture.m_Width), static_cast<f32>(m_BlurTexture.m_Height));

    // The models to draw: those of the source scene with a virtual render component.
    SceneObj* source = m_CameraType == CAMERA_ORTHO ? m_SourceOrthoScene : m_SourceScene;
    source->waitUpdateTask();
    for (ModelObj* model : source->m_Models) {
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
            m_SourceScene->waitUpdateTask();
            m_CameraAspect = FindMonitorAspect(m_SourceScene);
        }
        switch (m_CameraType) {
        case CAMERA_FRAME: {
            // Frame the models' boxes from +z.
            nn::g3d::Aabb bounds;
            for (size_t i = 0; i < m_Models.size(); i++) {
                VirtualRenderComponent* component = FindComponent<VirtualRenderComponent>(m_Models[i]);
                if (component == nullptr) {
                    continue;
                }
                const nn::g3d::Aabb& box = component->calcBounds();
                if (i == 0) {
                    bounds = box;
                } else {
                    bounds.Merge(bounds, box);
                }
            }
            m_BoundsMin._v = bounds.min._v;
            m_BoundsMax._v = bounds.max._v;
            f32 center[3];
            f32 half[3];
            for (s32 axis = 0; axis < 3; axis++) {
                center[axis] = (m_BoundsMax._v[axis] + m_BoundsMin._v[axis]) * 0.5f;
                half[axis] = m_BoundsMax._v[axis] - center[axis];
            }
            m_BoundsDir = {{0.0f, 0.0f, 0.0f, 0.0f}};
            f32 angle = m_CameraAspect < 1.0f ? m_CameraAspect * m_Fovy : m_Fovy;
            f32 distance = math::Vec3(half[0], half[1], half[2]).Length() / std::sin(angle);
            m_CaptureRangeOffset = {{(m_BoundsMin._v[0] + m_BoundsMax._v[0]) * 0.5f,
                                     (m_BoundsMin._v[1] + m_BoundsMax._v[1]) * 0.5f,
                                     (m_BoundsMin._v[2] + m_BoundsMax._v[2]) * 0.5f,
                                     (m_BoundsMin._v[3] + m_BoundsMax._v[3]) * 0.5f}};
            m_At = {center[0], center[1], center[2]};
            m_Eye = {center[0], center[1], center[2] + distance};
            m_FramedEye = {{m_Eye.x, m_Eye.y, m_Eye.z, 0.0f}};
            f32 extent[3];
            for (s32 axis = 0; axis < 3; axis++) {
                extent[axis] = m_BoundsMax._v[axis] - m_CaptureRangeOffset._v[axis];
            }
            m_CaptureRangeScale = {{extent[0] + extent[0], extent[1] + extent[1], extent[2] + extent[2], 0.0f}};
            break;
        }
        case CAMERA_FRAMED:
        case CAMERA_PERSPECTIVE: {
            // Move the eye; the target follows across the view plane.
            const nn::util::Vector3fType& eye = m_CameraType == CAMERA_FRAMED ? m_FramedEye : m_CameraPos;
            f32 delta[3] = {eye._v[0] - m_Eye.x, eye._v[1] - m_Eye.y, eye._v[2] - m_Eye.z};
            m_Eye = {eye._v[0], eye._v[1], eye._v[2]};
            f32 depth = delta[0] * 0.0f + delta[1] * 0.0f + delta[2] * 1.0f;
            m_At.x += delta[0] + depth * -0.0f;
            m_At.y += delta[1] + depth * -0.0f;
            m_At.z += delta[2] + depth * -1.0f;
            break;
        }
        case CAMERA_ORTHO:
            m_Eye = {0.0f, 0.0f, 1000.0f};
            m_At = {0.0f, 0.0f, 0.0f};
            m_Up.y = 1.0f;
            m_Up.z = 0.0f;
            break;
        default:
            break;
        }
    }

    // The view and the projection.
    math::Vec3 eye(m_Eye.x, m_Eye.y, m_Eye.z);
    math::Vec3 at(m_At.x, m_At.y, m_At.z);
    math::Vec3 up(m_Up.x, m_Up.y, m_Up.z);
    math::Mtx43 view;
    nn::util::neon::MatrixLookAtRightHanded(&view._m, eye._v, at._v, up._v);
    // TODO: main inlines the projection with nn::util::TanEst and multiplies it into the view
    // element by element.
    math::Mtx44 proj = math::Mtx44::PerspectiveFieldOfViewRightHanded(m_Fovy, m_CameraAspect, m_Near, m_Far);
    nn::util::MatrixRowMajor4x4fType viewProj;
    viewProj._m = nn::util::neon::MatrixMultiply4x3(view._m, proj._m);
    nn::util::MatrixStore(&m_ViewProjMtx, viewProj);

    Constants* constants = m_Constants.map<Constants>();
    constants->m_Eye[0] = m_Eye.x;
    constants->m_Eye[1] = m_Eye.y;
    constants->m_Eye[2] = m_Eye.z;
    for (s32 row = 0; row < 4; row++) {
        for (s32 column = 0; column < 4; column++) {
            constants->m_ViewProj[row][column] = m_ViewProjMtx.m[column][row];
        }
    }
    m_Constants.unmap();

    // Show each monitor's texture on the monitor models of the source scene.
    m_SourceScene->waitUpdateTask();
    for (ModelObj* model : m_SourceScene->m_Models) {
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
        m_ElementManager->m_ViewMode = 0;
        if (m_Camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType cameraViewProj;
            cameraViewProj._m = nn::util::neon::MatrixMultiply4x3(m_Camera->m_ViewMtx._m, m_Camera->m_ProjMtx._m);
            nn::util::MatrixStore(&m_ElementManager->m_ViewProjMtx, cameraViewProj);
        }
    } else {
        elements->m_DepthTest = true;
        for (s32 i = 0; i < element::Manager::VARIANT_COUNT; i++) {
            nvnDepthStencilStateSetDepthTestEnable(elements->m_DepthStencilStates[i].GetNvnDepthStencilState(), true);
        }
        m_ElementManager->m_ViewMode = 1;
        m_ElementManager->m_Eye = {{m_Eye.x, m_Eye.y, m_Eye.z, 0.0f}};
    }
}

// 0x71009dc160
void VirtualScene::draw(CommandBuffer& buffer) {
    if (!m_IsBegun || m_Models.empty()) {
        return;
    }
    m_Manager->m_UpdateFlags &= ~0x40ull;
    setRendererView();
    util::Collect(m_Models, m_ElementManager.get(), static_cast<CollectType>(m_Pass), true);
    m_Manager->m_UpdateFlags |= 0x40ull;

    nn::gfx::GpuAddress address;
    if (m_CameraType == CAMERA_ORTHO) {
        m_Camera->m_Uniform.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    } else {
        m_Constants.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, sizeof(Constants));
        buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, sizeof(Constants));
    }

    for (s32 i = 0; i < m_MonitorCount; i++) {
        util::TextureSet& monitor = m_Monitors[i];
        const nn::gfx::ColorTargetView* target = monitor.m_Texture->m_Targets.get();
        nn::gfx::DepthStencilView* depth = m_MonitorDepth->m_Targets.get();
        buffer.current().ClearColor(const_cast<nn::gfx::ColorTargetView*>(target), 0.0f, 0.0f, 0.0f,
                                    m_ClearsAlphaZero ? 0.0f : 1.0f, nullptr);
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
                1);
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
        m_ElementManager->drawPicked(buffer, 0, 0x25);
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
                                 GaussianFilter* filter = m_GaussianFilter.get();
                                 s32 options[5] = {0, 0, 0, 0, 0};
                                 filter->m_Selector.find(options, 5)->load(buffer.current());
                                 nn::gfx::GpuAddress address;
                                 filter->m_ParamBuffer.getGpuAddress(&address);
                                 buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                    filter->m_ParamBuffer.m_Size);
                                 filter->m_ParamBuffer.getGpuAddress(&address);
                                 buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                    filter->m_ParamBuffer.m_Size);
                             });
        util::DrawFullScreen(buffer, monitor.m_Texture.get(), m_BlurTexture.m_Texture.get(), m_Sampler,
                             [this](CommandBuffer& buffer, nn::gfx::ColorTargetView* target) {
                                 GaussianFilter* filter = m_GaussianFilter.get();
                                 s32 options[5] = {0, 1, 0, 0, 0};
                                 filter->m_Selector.find(options, 5)->load(buffer.current());
                                 nn::gfx::GpuAddress address;
                                 filter->m_LateParamBuffer.getGpuAddress(&address);
                                 buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address,
                                                                    filter->m_LateParamBuffer.m_Size);
                                 filter->m_LateParamBuffer.getGpuAddress(&address);
                                 buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, address,
                                                                    filter->m_LateParamBuffer.m_Size);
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

// Inlined into the constructor.
void VirtualScene::_initializeResource() {
    m_Eye = {0.0f, 0.0f, -1.0f};
    m_At = {0.0f, 0.0f, 0.0f};
    m_Up = {0.0f, 1.0f, 0.0f};
    m_Fovy = nn::util::FloatPi / nn::util::detail::FloatDegree180 * 25.0f;
    m_CameraAspect = 16.0f / 9.0f;
    m_Near = 1.0f;
    m_Far = 10000.0f;
    m_OrthoLeft = -960.0f;
    m_OrthoTop = 540.0f;
    m_OrthoBottom = -540.0f;
    m_OrthoRight = 960.0f;
    m_ResolutionType = 2;
    m_Constants.m_Current ^= 1;
    for (s32 i = 0; i < MONITOR_COUNT; i++) {
        m_Monitors[i].initialize(0x400, 0x400, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, nullptr, nullptr,
                                 [](nn::gfx::SamplerInfo& info) {
                                     info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                                     info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                                 });
    }
    TextureInitArg arg;
    arg.m_Width = 0x400;
    arg.m_Height = 0x400;
    arg.m_Depth = 1;
    arg.m_ArrayLength = 1;
    arg.m_Format = static_cast<nn::gfx::ImageFormat>(0xa07);  // FIXME: the depth format's enum name
    arg.m_GpuAccessFlags = 0x120;
    arg.m_MemoryIndex = 2;
    arg.m_TileMode = 2;
    arg.m_MultisampleCount = 1;
    m_MonitorDepth.reset(new DepthBuffer(m_Manager));
    m_MonitorDepth->initialize(arg);
    m_MonitorDepth->createTargets(arg.m_ArrayLength);
}

// 0x71009dc15c
void VirtualScene::prepareDraw() {}

// 0x71009dc70c
bool VirtualScene::onEvent(s32 event, const void* arg) {
    if (event == 1) {
        m_UsesScreenAspect = true;
    }
    return event == 1;
}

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
