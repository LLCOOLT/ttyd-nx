// gfx::CaptureImageUI.

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/texture.h"
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_Nvn.h"
#include "gfx/script_targets.h"

namespace gfx {

static_assert(offsetof(CaptureImageUI, m_Scene) == 0x630, "");

CaptureImageUI::~CaptureImageUI() {
    m_Finalizer.finalize();
}

void CaptureImageUI::calc() {
    ScreenSpaceObj::calc();
}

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

// Clears `target` and draws into it (inlined into draw).
static void BeginCapture(CommandBuffer& buffer, ColorBuffer* target) {
    buffer.current().ClearColor(target->m_Targets.get(), 0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    util::SetRenderTargets(buffer, target, nullptr, true);
}

// 0x710094d110
// The scene's elements collected with flag 0x80 are drawn opaque into the newest capture of
// "CaptureImage", at its size, then blended into the other capture.
void CaptureImageUI::draw(CommandBuffer& buffer) {
    if (!m_IsCaptureRequested && !m_IsCaptureKept) {
        return;
    }
    SceneObj* scene = m_Scene;
    s32 count = scene->m_ElementManager->pickup(
        [](const element::Element* e) { return (e->m_CollectType & 0x80) != 0; }, 1);
    if (count >= 1) {
        CaptureImage* capture = m_Manager->m_Renderer->find<CaptureImage>("CaptureImage");
        if (capture != nullptr) {
            ColorBuffer* target = capture->m_StackBuffers[capture->m_StackIndex];
            BeginCapture(buffer, target);
            const nn::gfx::TextureInfo* info = target->m_Info.get();
            scene->m_HasCustomSize = true;
            scene->m_CustomWidth = info->GetWidth();
            scene->m_CustomHeight = info->GetHeight();
            BindCamera(buffer, m_Camera);
            ResetDrawCache(m_Manager);
            scene->m_ElementManager->drawPicked(buffer, 0, 0x25);

            BeginCapture(buffer, capture->m_StackBuffers[1 - capture->m_StackIndex]);
            buffer.current().SetBlendState(&m_Blend);
            ResetDrawCache(m_Manager);
            scene->m_ElementManager->drawPicked(buffer, 1, 0x1d);
            scene->m_HasCustomSize = false;
            scene->m_CustomWidth = 0;
            scene->m_CustomHeight = 0;
        }
    }
    m_IsCaptureRequested = false;
}

}  // namespace gfx
