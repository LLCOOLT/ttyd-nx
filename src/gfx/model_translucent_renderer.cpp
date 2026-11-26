// gfx::ModelTranslucentRenderer.
//
// Lambda numbers: draw's element filter is $_0 and the constructor's lambdas $_1-$_4
// so the constructor comes
// last here.

#include "gfx/model_translucent_renderer.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(ModelTranslucentRenderer, m_Shaders) == 0x630, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Blend) == 0x6e8, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Sampler) == 0x720, "");
static_assert(offsetof(ModelTranslucentRenderer, m_Scene) == 0x7a8, "");

// Incomplete: only the pickup of each translucent model's elements is written; the drawing
// around it is not decompiled yet, so the function stays U.
void ModelTranslucentRenderer::calc() {}

void ModelTranslucentRenderer::draw(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    for (ModelObj* model : m_Scene->m_Models) {
        const ModelTranslucentComponent* component = FindComponent<ModelTranslucentComponent>(model);
        if (component == nullptr) {
            continue;
        }
        elements->pickup(
            [component](const element::Element* e) {
                return e->m_Owner.get<ModelTranslucentComponent>() == component && e->m_CollectType == 1;
            },
            1);
    }
}

// Incomplete: the shaders and the rasterizer state set up before the states are not decompiled
// yet (the function stays U).
ModelTranslucentRenderer::ModelTranslucentRenderer(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthTestWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_NoDepth,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDefault();
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(false);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_Blend, 0, 1, 0xf, false);
    m_Finalizer += &m_Blend;
}

// The finalizer's own destructor finalizes what the constructor handed it.
ModelTranslucentRenderer::~ModelTranslucentRenderer() {}

bool ModelTranslucentRenderer::onEvent(s32 event, const void* arg) {
    return false;
}

}  // namespace gfx
