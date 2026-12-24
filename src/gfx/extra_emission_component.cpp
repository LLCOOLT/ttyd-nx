// gfx::ExtraEmissionComponent: an emission colour laid over a model's own; and gfx::util::SetMaterialParam,
// which writes one parameter of a material.

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

ExtraEmissionComponent::~ExtraEmissionComponent() {}

/**
 * While enabled, writes the emission to every shape's effect parameters and to each shape's material
 * "emission" parameter.
 */
void ExtraEmissionComponent::calc() {
    if (!m_Enable) {
        return;
    }
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    size_t count = g3dModel->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        nn::util::Vector3fType value = {nn::util::neon::VectorSet(m_Emission, m_ColorBlend, 0.0f)};
        m_Model->setShapeEffectParams(i, m_Emission, m_ColorBlend, 0.0f);
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = model->GetShape(i)->GetResource()->GetMaterialIndex();
        util::SetMaterialParam(m_Model, m_Model->m_Materials[materialIndex]->m_Res->GetName(), "emission", value);
    }
}

namespace util {

/**
 * Writes `value` to shader parameter `param` of material `material` of `model`; false when the model has no
 * such material or parameter (ExtraEmissionComponent's and MapOpenComponent's calc).
 */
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
