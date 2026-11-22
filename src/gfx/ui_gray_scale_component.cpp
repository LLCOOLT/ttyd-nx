// gfx::UiGrayScaleComponent.

#include "gfx/ui_gray_scale_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

static nn::g3d::ModelObj* GetG3dModel(models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
}

UiGrayScaleComponent::~UiGrayScaleComponent() {}

void UiGrayScaleComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    m_MaterialRates.reset(new f32[GetG3dModel(model)->GetMaterialCount()]());
    for (size_t i = 0; i < GetG3dModel(m_Model)->GetMaterialCount(); i++) {
        m_MaterialRates[i] = 0.0f;
    }
}

void UiGrayScaleComponent::calc() {
    if (!m_IsDirty) {
        return;
    }
    for (size_t i = 0; i < GetG3dModel(m_Model)->GetShapeCount(); i++) {
        m_Model->setShapeEffectParams(
            i,
            m_Rate != 0.0f ? m_Rate
                           : m_MaterialRates[GetG3dModel(m_Model)->GetShape(i)->GetResource()->GetMaterialIndex()],
            0.0f, 0.0f);
    }
    m_IsDirty = false;
}

}  // namespace gfx
