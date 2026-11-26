// gfx::CombineAlbedoScene.
//
// Lambda numbers: _drawCore's element filter is $_0 and the constructor's lambdas $_1-$_5
// so the constructor comes
// last here.

#include "gfx/combine_albedo_scene.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(CombineAlbedoScene, m_Scene) == 0x700, "");
static_assert(offsetof(CombineAlbedoScene, m_DepthTestWrite) == 0x738, "");
static_assert(offsetof(CombineAlbedoScene, m_AlphaMaxBlend) == 0x790, "");
static_assert(offsetof(CombineAlbedoScene, m_Sampler) == 0x7e0, "");
static_assert(offsetof(CombineAlbedoScene, m_ClearDepthShader) == 0x860, "");
static_assert(offsetof(CombineAlbedoScene, m_TargetCount) == 0x900, "");

// Incomplete: only the pickup of each combining model's elements is written; the drawing around
// it is not decompiled yet, so the function stays U.
void CombineAlbedoScene::_drawCore(CommandBuffer& buffer, int taskIndex, bool first, bool second) const {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    for (ModelObj* model : m_Scene->m_Models) {
        const CombineAlbedoComponent* component = FindComponent<CombineAlbedoComponent>(model);
        if (component == nullptr) {
            continue;
        }
        elements->pickup(
            [component](const element::Element* e) {
                const CombineAlbedoComponent* owner = e->m_Owner.get<CombineAlbedoComponent>();
                return owner != nullptr && owner == component;
            },
            0);
    }
}

// Incomplete: the scene, shaders and frame buffers set up around the states are not decompiled yet
// (the function stays U).
CombineAlbedoScene::CombineAlbedoScene(Manager& manager) : SceneObj(manager) {
    util::InitializeDepthStencilState(
        &m_DepthTestWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_DepthGreater,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilWriteMask(7);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Greater);
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilRef(1);
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilClear,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_AlphaMaxBlend, 1, 1, 0xf, false,
                               [](nn::gfx::BlendTargetStateInfo& info, int index) {
                                   info.SetAlphaBlendFunction(nn::gfx::BlendFunction_Max);
                                   info.SetSourceAlphaBlendFactor(nn::gfx::BlendFactor_One);
                                   info.SetDestinationAlphaBlendFactor(nn::gfx::BlendFactor_Zero);
                               });
    m_Finalizer += &m_AlphaMaxBlend;
    util::InitializeBlendState(&m_Blend, 0, 1, 0xf, false);
    m_Finalizer += &m_Blend;
    m_Sampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
        },
        &m_Finalizer);
}

// The finalizer's own destructor finalizes the states.
CombineAlbedoScene::~CombineAlbedoScene() {}

bool CombineAlbedoScene::destroy() {
    m_Finalizer.finalize();
    SceneObj::destroy();
    return false;
}

void CombineAlbedoScene::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

// Collects the scene's models with the manager's update flag 0x40 cleared for the time.
// Stays U: main loads the camera before the renderer and the pass (as in SceneObj::prepareDraw,
// also U); here the camera load is scheduled last.
void CombineAlbedoScene::prepareDraw() {
    m_Manager->m_UpdateFlags &= ~0x40ull;
    setRendererView();
    CollectModels(m_Models, m_ElementManager.get(), m_Pass, true);
    m_Manager->m_UpdateFlags |= 0x40;
}

}  // namespace gfx
