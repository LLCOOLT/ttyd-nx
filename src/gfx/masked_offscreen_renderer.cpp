// gfx::MaskedOffscreenRenderer: draws an off-screen picture where models have set a mask. Keep the functions
// in this order: the names of the file's lambdas are numbered by it.

#include "gfx/masked_offscreen_renderer.h"

#include <functional>
#include <vector>

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/shape.h"
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(MaskedOffscreenRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_Elements) == 0x5c0, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_StencilWrite) == 0x5c8, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_StencilClear) == 0x600, "");

/** Binds the camera's constants to slot 2 of the vertex and pixel stages. */
static void BindCamera(CommandBuffer& buffer, Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    auto& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
}

/** Forgets what the draw thread bound last, so that the next draws bind their states again. */
static void ResetDrawCache(Manager* manager) {
    Renderer* renderer = manager->m_Renderer;
    renderer->m_DrawCaches[renderer->m_Manager->getDrawThreadIndex()] = {};
}

/**
 * Sets the render type of the off-screen components of `models` to `type`, but for RENDER_TYPE_CAPTURE ones.
 */
static void SetOffscreenRenderType(const std::vector<ModelObj*>& models, s32 type) {
    for (ModelObj* model : models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component != nullptr && component->m_RenderType != OffscreenComponent::RENDER_TYPE_CAPTURE) {
            component->m_RenderType = type;
        }
    }
}

MaskedOffscreenRenderer::MaskedOffscreenRenderer(Manager& manager) : RenderObj(manager) {
    util::InitializeDepthStencilState(&m_StencilWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(1);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_StencilTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(0xfe);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        front.SetStencilRef(1);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_StencilClear, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
    element::Manager::InitArg arg;
    arg.m_IsParallel = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "MaskedOffscreenRenderer";
    m_Elements.reset(new element::Manager(arg));
}

namespace {
const auto StencilSetup = [](SubRenderPass, nn::gfx::DepthStencilState& state, const element::Element* e, const element::Element*, bool) {
    bool masked = (e->m_Flags & Shape::SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE) != 0;
    pfnc_nvnDepthStencilStateSetStencilFunc(state.GetNvnDepthStencilState(), NVN_FACE_FRONT, masked ? 6 : 3);
    pfnc_nvnDepthStencilStateSetStencilFunc(state.GetNvnDepthStencilState(), NVN_FACE_BACK, masked ? 6 : 3);
    state.ToData()->nvnStencilBackRef = e->m_RenderFlags | 1;
    state.ToData()->nvnStencilFrontRef = e->m_RenderFlags | 1;
};
}  // namespace

/** Sets the depth-stencil state and setup that drawPicked applies to `elements`. */
static void SetDepthStencil(element::Manager* elements, nn::gfx::DepthStencilState* state,
                            decltype(elements->m_DepthStencilSetup) setup) {
    elements->m_DepthStencilOverride = state;
    elements->m_DepthStencilSetup = setup;
}

/**
 * The opaque models of the off-screen scene mark the stencil, the elements of
 * RENDER_CATEGORY_MASKED_OFFSCREEN of m_Scene are drawn with the stencil test (first those drawn inside the
 * mask, then those marked SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE), and the stencil is cleared again.
 */
void MaskedOffscreenRenderer::draw(CommandBuffer& buffer) {
    // FAKE: the scene is looked up as a RenderObj and cast here.
    SceneObjOffscreen* offscreen =
        dynamic_cast<SceneObjOffscreen*>(m_Manager->m_Renderer->find<RenderObj>("offScreenScene"));
    offscreen->waitUpdateTask();
    // The models are copied for the collection only: the copy is freed before the loop.
    bool hasMask = false;
    {
        std::vector<ModelObj*> models = offscreen->m_Models;
        if (models.empty()) {
            return;
        }
        util::Collect(models, m_Elements.get(), COLLECT_TYPE_DEFAULT, true);
        s32 maskCount = m_Elements->pickup(
            element::MakeFilter([](const element::Element* e) {
                bool opaque = (e->m_CollectType & element::COLLECT_ALL) != 0 &&
                              static_cast<u32>(e->m_RenderCategory) <= RENDER_CATEGORY_DRAWN_WITH_SCENE_LAST &&
                              ((RENDER_CATEGORIES_DRAWN_WITH_SCENE >> e->m_RenderCategory) & 1) != 0;
                const OffscreenComponent* owner = e->m_Owner.get<OffscreenComponent>();
                if (owner == nullptr) {
                    return false;
                }
                s32 renderType = owner->m_RenderType;
                return opaque && renderType == OffscreenComponent::RENDER_TYPE_ALL;
            }),
            element::MakeCompare(
                [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
        hasMask = maskCount > 0;
    }

    bool isStencilWritten = false;
    for (s32 i = 0; i < 2; i++) {
        element::Filter filters[2] = {element::MakeFilter([](const element::Element* e) {
                                          u32 flags = e->m_Flags;
                                          return e->m_RenderCategory == RENDER_CATEGORY_MASKED_OFFSCREEN &&
                                                 (flags & Shape::SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE) == 0;
                                      }),
                                      element::MakeFilter([](const element::Element* e) {
                                          u32 flags = e->m_Flags;
                                          return e->m_RenderCategory == RENDER_CATEGORY_MASKED_OFFSCREEN &&
                                                 (flags & Shape::SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE) != 0;
                                      })};
        s32 count = m_Scene->m_ElementManager->pickup(
            filters[i],
            element::MakeCompare([](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
        if (count > 0) {
            if (!isStencilWritten && hasMask) {
                isStencilWritten = true;
                SceneObjOffscreen* maskScene = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
                // FAKE: the models are named before the camera is read.
                const std::vector<ModelObj*>& maskModels = maskScene->m_Models;
                Camera* camera = maskScene->m_Camera;
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
                BindCamera(buffer, camera);
                ResetDrawCache(m_Manager);
                buffer.current().SetDepthStencilState(&m_StencilWrite);
                SetOffscreenRenderType(maskModels, OffscreenComponent::RENDER_TYPE_MASK);
                m_Elements->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_OFFSCREEN_SHADOW);
                SetOffscreenRenderType(maskModels, OffscreenComponent::RENDER_TYPE_ALL);
                nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
                std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
            }
            BindCamera(buffer, m_Camera);
            ResetDrawCache(m_Manager);
            // The stencil test of a masked element: equal to its layer bit, or not equal with
            // SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE.
            SetDepthStencil(m_Scene->m_ElementManager.get(), &m_StencilTest, StencilSetup);
            m_Scene->m_ElementManager->drawPicked(buffer, 0, MODEL_SHADER_AUTO);
            SetDepthStencil(m_Scene->m_ElementManager.get(), nullptr, nullptr);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
        }
    }

    if (isStencilWritten) {
        // FAKE: looked up as a RenderObj and cast, as at the top.
        SceneObjOffscreen* clearScene =
            dynamic_cast<SceneObjOffscreen*>(m_Manager->m_Renderer->find<RenderObj>("offScreenScene"));
        Camera* camera = clearScene->m_Camera;
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        ResetDrawCache(m_Manager);
        buffer.current().SetDepthStencilState(&m_StencilClear);
        BindCamera(buffer, camera);
        SetOffscreenRenderType(clearScene->m_Models, OffscreenComponent::RENDER_TYPE_MASK);
        m_Elements->drawPicked(buffer, element::KEEP_DEPTH_STENCIL, MODEL_SHADER_OFFSCREEN_SHADOW);
        SetOffscreenRenderType(clearScene->m_Models, OffscreenComponent::RENDER_TYPE_ALL);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
    }
}

MaskedOffscreenRenderer::~MaskedOffscreenRenderer() {
    Manager* manager = g_Manager;
    m_StencilWrite.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_StencilTest.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_StencilClear.Finalize(&manager->m_Device);
}

/** Views m_Elements from the off-screen scene's camera. */
void MaskedOffscreenRenderer::calc() {
    SceneObjOffscreen* offscreen = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
    if (offscreen != nullptr) {
        Camera* camera = offscreen->m_Camera;
        if (camera != nullptr) {
            auto* view = camera->m_View;
            element::Manager* elements = m_Elements.get();
            elements->m_ViewMode = element::Manager::VIEW_MODE_EYE;
            elements->m_Eye = view->m_Eye;
        }
    }
}

/** Nothing to wait for: the caller may delete the object at once. */
bool MaskedOffscreenRenderer::destroy() {
    return true;
}

}  // namespace gfx
