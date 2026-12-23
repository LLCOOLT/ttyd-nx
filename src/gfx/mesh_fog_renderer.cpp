// gfx::MeshFogRenderer.
//
// Lambda numbers: draw's element filter is $_0 and the constructor's lambdas $_1-$_2
// so the constructor comes
// after draw here.

#include "gfx/mesh_fog_renderer.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(MeshFogRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MeshFogRenderer, m_Camera) == 0x5b8, "");
static_assert(offsetof(MeshFogRenderer, m_Sampler) == 0x5c0, "");
static_assert(offsetof(MeshFogRenderer, m_DepthTest) == 0x668, "");

// Draws the soft fog cards (elements of shader type 0x26) over the lit scene, after the opaque
// forward objects: each card fades where it meets the depth buffer.
// TODO: the stack frame differs (main overlaps the element filter, the camera's address and the
// depth slot in one 0x28-byte area; 0x70 against 0x60 here).
// 0x7100946894
void MeshFogRenderer::draw(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x26; }, 0);
    if (count == 0) {
        return;
    }
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);

    // The camera's constants, for both the vertex and the pixel shaders.
    {
        nn::gfx::GpuAddress address;
        m_Camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.current();
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
        current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    }

    // The scene's depth, which the shader compares with the card's own depth.
    nn::gfx::DescriptorSlot depth = std::shared_ptr<FrameBuffer>(m_Manager->m_FrameBuffer)->getDepthSlot();
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depth, m_Sampler.m_Slot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthTest);
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, 5, 0);
}

MeshFogRenderer::MeshFogRenderer(Manager& manager) : RenderObj(manager) {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {});
    util::InitializeBlendState(&m_Blend, 1, 1, 0xf, false);
    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthWriteEnabled(false);
        info.SetStencilTestEnabled(false);
    });
}

MeshFogRenderer::~MeshFogRenderer() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_DepthTest.Finalize(device);
    util::FinalizeBlendState(&m_Blend);
    m_Sampler.m_Sampler.Finalize(&g_Manager->m_Device);
    m_Finalizer.finalize();
}

// Has nothing to update.
void MeshFogRenderer::calc() {}

bool MeshFogRenderer::destroy() {
    return true;
}

}  // namespace gfx
