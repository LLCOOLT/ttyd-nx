// gfx::UiGrayScaleComponent.

#include "gfx/ui_gray_scale_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

/** The g3d model behind a model object. */
static nn::g3d::ModelObj* GetG3dModel(models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
}

/** Gives the effect parameters of one shape, sent to the GPU for the next two frames. */
static inline void SetShapeDrawEffectParams(models::ShapeDraw* draw, f32 x, f32 y, f32 z) {
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

UiGrayScaleComponent::~UiGrayScaleComponent() {}

/** Binds the component to `model`, every material at rate 0. */
void UiGrayScaleComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    m_MaterialRates.reset(new f32[GetG3dModel(model)->GetMaterialCount()]());
    for (size_t i = 0; i < GetG3dModel(m_Model)->GetMaterialCount(); i++) {
        m_MaterialRates[i] = 0.0f;
    }
}

/** Writes the rates to the shapes after a change. */
void UiGrayScaleComponent::calc() {
    if (!m_IsDirty) {
        return;
    }
    for (size_t i = 0; i < GetG3dModel(m_Model)->GetShapeCount(); i++) {
        // FAKE: __builtin_expect_with_probability: keeps the material-rate arm first in LSR's IVUsers order
        // (s32 shl/ashr indexing) while placing it before the LSR-indexed m_Rate arm in block layout, and
        // keeps m_ShapeDraws[i].get() separate per arm until the load.
        if (__builtin_expect_with_probability(m_Rate == 0.0f, 0, 0.51)) {
            u16 materialIndex = (GetG3dModel(m_Model)->GetShape(0) + i)->GetResource()->GetMaterialIndex();
            models::ShapeDraw* draw = m_Model->m_ShapeDraws[static_cast<s32>(i)].get();
            SetShapeDrawEffectParams(draw, m_MaterialRates[materialIndex], 0.0f, 0.0f);
        } else {
            SetShapeDrawEffectParams(m_Model->m_ShapeDraws[i].get(), m_Rate, 0.0f, 0.0f);
        }
    }
    m_IsDirty = false;
}

/** Sets the rate of the material called `material`. */
void UiGrayScaleComponent::setMaterialRate(const char* material, f32 rate) {
    const nn::g3d::ResDic* materials = GetG3dModel(m_Model)->GetResource()->GetMaterialDic();
    if (materials == nullptr) {
        return;
    }
    s32 index = materials->FindIndex(material);
    if (index < 0) {
        return;
    }
    if (m_MaterialRates[index] != rate) {
        m_MaterialRates[index] = rate;
        m_IsDirty = true;
    }
}

}  // namespace gfx
