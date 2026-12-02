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

// 0x7100946f40
void UiGrayScaleComponent::calc() {
    if (!m_IsDirty) {
        return;
    }
    for (s32 i = 0; i < GetG3dModel(m_Model)->GetShapeCount(); i++) {
        if (m_Rate != 0.0f) {
            m_Model->setShapeEffectParams(i, m_Rate, 0.0f, 0.0f);
        } else {
            m_Model->setShapeEffectParams(
                i, m_MaterialRates[GetG3dModel(m_Model)->GetShape(i)->GetResource()->GetMaterialIndex()], 0.0f, 0.0f);
        }
    }
    m_IsDirty = false;
}

// 0x7100947034
void UiGrayScaleComponent::setMaterialRate(f32 rate, const char* material) {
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
