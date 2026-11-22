// gfx::MeshFogRenderer.
//
// Lambda numbers: draw's element filter is $_0 and the constructor's lambdas $_1-$_2
// so the constructor comes
// after draw here.

#include "gfx/mesh_fog_renderer.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(MeshFogRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MeshFogRenderer, m_Sampler) == 0x5c0, "");
static_assert(offsetof(MeshFogRenderer, m_DepthTest) == 0x668, "");

// Incomplete: only the pickup is written; the drawing is not decompiled yet (the function stays U).
void MeshFogRenderer::draw(CommandBuffer& buffer) {
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_ShaderType == 0x26; }, 0);
    if (count == 0) {
        return;
    }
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

void MeshFogRenderer::calc() {}

bool MeshFogRenderer::destroy() {
    return true;
}

}  // namespace gfx
