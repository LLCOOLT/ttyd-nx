// gfx::MaskedModelRenderer.
//
// Lambda numbers: draw's filters and sort functions are $_0-$_3 and the constructor's lambdas
// $_4-$_6, so the constructor
// comes after draw here.

#include "gfx/masked_model_renderer.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(MaskedModelRenderer, m_Scene) == 0x5b0, "");
static_assert(offsetof(MaskedModelRenderer, m_MaskWrite) == 0x5c0, "");
static_assert(offsetof(MaskedModelRenderer, m_MaskClear) == 0x5f8, "");

// Incomplete: only the two pickups are written; the drawing is not decompiled yet (the function
// stays U).
void MaskedModelRenderer::draw(CommandBuffer& buffer) {
    element::Manager* elements = m_Scene->m_ElementManager.get();
    if (elements->pickup([](const element::Element* e) { return e->m_ShaderType == 0x10; },
                         [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; }) ==
        0) {
        return;
    }
    elements->pickup([](const element::Element* e) { return e->m_ShaderType == 0x27; },
                     [](const element::Element* a, const element::Element* b) { return a->m_Depth > b->m_Depth; });
}

MaskedModelRenderer::MaskedModelRenderer(Manager& manager) : RenderObj(manager) {
    util::InitializeDepthStencilState(&m_MaskWrite, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_MaskTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetStencilFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Keep);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Keep);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
        front.SetStencilRef(1);
        back.SetStencilRef(1);
    });
    util::InitializeDepthStencilState(&m_MaskClear, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(false);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Always);
        info.SetStencilTestEnabled(true);
        info.SetStencilReadMask(1);
        info.SetStencilWriteMask(1);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetStencilFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Zero);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
    });
}

MaskedModelRenderer::~MaskedModelRenderer() {
    m_MaskWrite.Finalize(&g_Manager->m_Device);
    m_MaskTest.Finalize(&g_Manager->m_Device);
    m_MaskClear.Finalize(&g_Manager->m_Device);
}

void MaskedModelRenderer::calc() {}

bool MaskedModelRenderer::destroy() {
    return true;
}

}  // namespace gfx
