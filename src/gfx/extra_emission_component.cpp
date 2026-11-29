// gfx::ExtraEmissionComponent and the material parameter helper next to it.

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

// 0x71009dec60
void ExtraEmissionComponent::calc() {
    if (!m_Enable) {
        return;
    }
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    size_t count = g3dModel->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        f32 emission = m_Emission;
        f32 colorBlend = m_ColorBlend;
        m_Model->setShapeEffectParams(i, emission, colorBlend, 0.0f);
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = model->GetShape(i)->GetResource()->GetMaterialIndex();
        nn::util::Vector3fType value = {nn::util::neon::VectorSet(emission, colorBlend, 0.0f)};
        util::SetMaterialParam(m_Model, m_Model->m_Materials[materialIndex]->m_Res->GetName(), "emission", value);
    }
}

namespace util {

// 0x71009ded58
bool SetMaterialParam(models::DefaultObj* model, const char* material, const char* param,
                      nn::util::Vector3fType value) {
    const nn::g3d::ResDic* materials = model->m_G3dModel.GetResource()->GetMaterialDic();
    if (materials == nullptr) {
        return false;
    }
    s32 materialIndex = materials->FindIndex(material);
    if (materialIndex < 0) {
        return false;
    }
    nn::g3d::MaterialObj* materialObj = model->m_G3dModel.GetMaterial(materialIndex);
    if (materialObj == nullptr) {
        return false;
    }
    const nn::g3d::ResDic* params = materialObj->GetResource()->GetShaderParamDic();
    if (params == nullptr) {
        return false;
    }
    s32 paramIndex = params->FindIndex(param);
    if (paramIndex < 0) {
        return false;
    }
    nn::util::VectorStore(static_cast<nn::util::Float3*>(materialObj->EditShaderParam(paramIndex)), value);
    return true;
}

}  // namespace util

}  // namespace gfx
