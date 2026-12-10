// gfx::MaskedOffscreenRenderer.
//
// Lambda numbers: draw's filters and sort functions are $_0-$_4, the constructor's lambdas
// $_5-$_7 and the depth-stencil setup at namespace scope $_8, so draw comes first here.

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
#include "gfx/util/model.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(MaskedOffscreenRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_Elements) == 0x5c0, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_StencilWrite) == 0x5c8, "");
static_assert(offsetof(MaskedOffscreenRenderer, m_StencilClear) == 0x600, "");

// Binds the camera's constants to slot 2 of the vertex and pixel stages.
static void BindCamera(CommandBuffer& buffer, Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
}

// Forgets what the draw thread bound last, so that the next draws bind their states again.
static void ResetDrawCache(Manager* manager) {
    Renderer* renderer = manager->m_Renderer;
    renderer->m_DrawCaches[renderer->m_Manager->getDrawThreadIndex()] = {};
}

// Sets the render type of the off-screen components of `models` to `type`, leaving those of
// type 1 (inlined into draw).
static void SetOffscreenRenderType(const std::vector<ModelObj*>& models, s32 type) {
    for (ModelObj* model : models) {
        OffscreenComponent* component = FindComponent<OffscreenComponent>(model);
        if (component != nullptr && component->m_RenderType != 1) {
            component->m_RenderType = type;
        }
    }
}

// 0x7100956aec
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
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "MaskedOffscreenRenderer";
    m_Elements.reset(new element::Manager(arg));
}

namespace {
const auto StencilSetup = [](s32, nn::gfx::DepthStencilState& state, const element::Element* e, const element::Element*, bool) {
    bool masked = (e->m_Flags & 0x40) != 0;
    // The NVN entry points are called directly: the function pointer is loaded before the
    // stencil function is chosen.
    pfnc_nvnDepthStencilStateSetStencilFunc(state.GetNvnDepthStencilState(), NVN_FACE_FRONT, masked ? 6 : 3);
    pfnc_nvnDepthStencilStateSetStencilFunc(state.GetNvnDepthStencilState(), NVN_FACE_BACK, masked ? 6 : 3);
    state.ToData()->nvnStencilBackRef = e->m_RenderFlags | 1;
    state.ToData()->nvnStencilFrontRef = e->m_RenderFlags | 1;
};
}

// 0x7100956fe4
// The opaque models of the off-screen scene mark the stencil, the elements of shader type 0x2b
// of m_Scene are drawn with the stencil test (those without flag 0x40, then those with it), and
// the stencil is cleared again.
void MaskedOffscreenRenderer::draw(CommandBuffer& buffer) {
    SceneObjOffscreen* offscreen = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
    if (offscreen == nullptr) {
        return;
    }
    offscreen->waitUpdateTask();
    std::vector<ModelObj*> models = offscreen->m_Models;
    if (models.empty()) {
        return;
    }
    util::Collect(models, m_Elements.get(), static_cast<CollectType>(9), true);
    bool hasMask = m_Elements->pickup(
                       element::MakeFilter([](const element::Element* e) {
                           bool opaque = (e->m_CollectType & 0x3ff) != 0 && static_cast<u32>(e->m_ShaderType) <= 0x2a &&
                                         ((0x631083e8015ULL >> e->m_ShaderType) & 1) != 0;
                           const OffscreenComponent* owner = e->m_Owner.get<OffscreenComponent>();
                           if (owner == nullptr) {
                               return false;
                           }
                           s32 renderType = owner->m_RenderType;
                           return opaque && renderType == 0;
                       }),
                       element::MakeCompare(
                           [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; })) > 0;

    bool isStencilWritten = false;
    element::Manager* elements = m_Scene->m_ElementManager.get();
    for (s32 i = 0; i < 2; i++) {
        s32 count = elements->pickup(
            i == 0 ? element::MakeFilter([](const element::Element* e) {
                u32 flags = e->m_Flags;
                return e->m_ShaderType == 0x2b && (flags & 0x40) == 0;
            })
                   : element::MakeFilter([](const element::Element* e) {
                         u32 flags = e->m_Flags;
                         return e->m_ShaderType == 0x2b && (flags & 0x40) != 0;
                     }),
            element::MakeCompare([](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }));
        if (count <= 0) {
            continue;
        }
        if (hasMask && !isStencilWritten) {
            isStencilWritten = true;
            SceneObjOffscreen* maskScene = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
            BindCamera(buffer, maskScene->m_Camera);
            ResetDrawCache(m_Manager);
            buffer.current().SetDepthStencilState(&m_StencilWrite);
            SetOffscreenRenderType(maskScene->m_Models, 2);
            m_Elements->drawPicked(buffer, 4, 0x16);
            SetOffscreenRenderType(maskScene->m_Models, 0);
            nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
            std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
        }
        BindCamera(buffer, m_Camera);
        ResetDrawCache(m_Manager);
        elements->m_DepthStencilOverride = &m_StencilTest;
        // The stencil test of an element of shader type 0x2b: equal to its layer bit, or not equal
        // with flag 0x40.
        decltype(elements->m_DepthStencilSetup) setup = StencilSetup;
        setup.swap(elements->m_DepthStencilSetup);
        elements->drawPicked(buffer, 0, 0x25);
        elements->m_DepthStencilOverride = nullptr;
        setup.swap(elements->m_DepthStencilSetup);
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
    }

    if (isStencilWritten) {
        SceneObjOffscreen* clearScene = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setDepthTarget(buffer);
        BindCamera(buffer, clearScene->m_Camera);
        ResetDrawCache(m_Manager);
        buffer.current().SetDepthStencilState(&m_StencilClear);
        SetOffscreenRenderType(clearScene->m_Models, 2);
        m_Elements->drawPicked(buffer, 4, 0x16);
        SetOffscreenRenderType(clearScene->m_Models, 0);
        std::shared_ptr<FrameBuffer>(m_Manager->m_GBuffer)->setRenderTargets(buffer);
    }
}

// 0x7100956e00
MaskedOffscreenRenderer::~MaskedOffscreenRenderer() {
    Manager* manager = g_Manager;
    m_StencilWrite.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_StencilTest.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_StencilClear.Finalize(&manager->m_Device);
}

// 0x7100956f30
void MaskedOffscreenRenderer::calc() {
    SceneObjOffscreen* offscreen = m_Manager->m_Renderer->find<SceneObjOffscreen>("offScreenScene");
    if (offscreen != nullptr) {
        Camera* camera = offscreen->m_Camera;
        if (camera != nullptr) {
            auto* view = camera->m_View;
            element::Manager* elements = m_Elements.get();
            elements->m_ViewMode = 1;
            elements->m_Eye = view->m_Eye;
        }
    }
}

bool MaskedOffscreenRenderer::destroy() {
    return true;
}

}  // namespace gfx
