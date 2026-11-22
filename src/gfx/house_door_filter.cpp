// gfx::HouseDoorFilter.
//
// Lambda numbers: _writeStencilMask's element filter is $_0 and the constructor's lambdas $_1-$_4
// so the constructor comes
// last here.

#include "gfx/house_door_filter.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"
#include "wld/chr/model.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"

namespace gfx {

static_assert(offsetof(HouseDoorFilter, m_Scene) == 0x630, "");
static_assert(offsetof(HouseDoorFilter, m_UniformBuffer) == 0x6f8, "");
static_assert(offsetof(HouseDoorFilter, m_MaskWrite) == 0x7f4, "");
static_assert(sizeof(HouseDoorFilter) == 0x850, "");

// Incomplete (inlined into draw): only the element query is written.
void HouseDoorFilter::_writeStencilMask(CommandBuffer& buffer) {
    m_Scene->m_ElementManager->pickup([](const element::Element* e) { return e->m_ShaderType == 13; }, 0);
}

// Incomplete: only the stencil mask pass is written; the function stays U.
void HouseDoorFilter::draw(CommandBuffer& buffer) {
    if (!m_IsFading) {
        return;
    }
    _writeStencilMask(buffer);
}

// The shape count of `model`'s resource model.
static s32 GetResShapeCount(models::DefaultObj* model) {
    return static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
}

// The render object the field map shows now, or null.
static models::DefaultObj* GetMapModel() {
    return wld::fld::g_Manager->m_GmapManager->getGmap()->m_Model->getCurrentObj();
}

static void ShowAllShapes(models::DefaultObj* model) {
    s32 count = GetResShapeCount(model);
    for (s32 i = 0; i < count; i++) {
        model->m_Shapes[i]->m_Visible = true;
    }
}

static void HideShapesNotCaptureMask(models::DefaultObj* model) {
    s32 count = GetResShapeCount(model);
    for (s32 i = 0; i < count; i++) {
        if (model->m_Shapes[i]->m_Category != models::NODE_CATEGORY_GFX_FILTER_MASK) {
            model->m_Shapes[i]->m_Visible = false;
        }
    }
}

void HouseDoorFilter::end() {
    m_IsFading = false;
    m_UsesExtAlphaFade = false;
    m_Fade = Fade();
    m_BakeFade.m_Time = 0.0f;
    m_BakeFade.m_Elapsed = 0.0f;
    m_BakeFade.m_BeginAlpha = 0.0f;
    m_BakeFade.m_EndAlpha = 1.0f;
    m_BakeFade.m_IsActive = false;
    showMapAll();
    if (m_BakeFadeModel != nullptr) {
        const std::string* names = m_BakeFadeMaterials.data();
        size_t count = m_BakeFadeMaterials.size();
        for (size_t i = 0; i < count; i++) {
            m_BakeFadeModel->setBakeFade(names[i].c_str(), 0.0f);
        }
    }
    m_BakeFadeModel = nullptr;
    m_BakeFadeMaterials.clear();
}

void HouseDoorFilter::showMapAll() {
    if (models::DefaultObj* map = GetMapModel()) {
        ShowAllShapes(map);
    }
    if (m_DoorShape != nullptr) {
        ShowAllShapes(m_DoorShape);
    }
}

void HouseDoorFilter::hideMapShapeNotCaptureMask() {
    if (models::DefaultObj* map = GetMapModel()) {
        HideShapesNotCaptureMask(map);
    }
    if (m_DoorShape != nullptr) {
        HideShapesNotCaptureMask(m_DoorShape);
    }
}

// Incomplete: the parameters set up before the states are not mapped (the function stays U).
HouseDoorFilter::HouseDoorFilter(Manager& manager)
    : ScreenSpaceObj(manager, {3, false, 0, 7, 7, nn::gfx::ComparisonFunction_Equal, true}) {
    m_Shader = std::make_shared<Shader>("housedoor", "blend_capture");
    m_Shader->selectProgram();
    util::InitializeBlendState(&m_Blend, 1, 1, 0xf, false);
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.clear<Params>();
    util::InitializeDepthStencilState(
        &m_MaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetStencilRef(1);
            back.SetStencilRef(1);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskNotEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
}

HouseDoorFilter::~HouseDoorFilter() {
    m_Finalizer.finalize();
}

}  // namespace gfx
