// gfx::MapOpenComponent.

#include <cmath>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"

namespace gfx {

MapOpenComponent::~MapOpenComponent() {}

namespace {

// An sRGB channel made linear.
inline f32 ToLinear(f32 value) {
    if (value <= 0.04045f) {
        return value / 12.92f;
    }
    return std::pow((value + 0.055f) / 1.055f, 2.4f);
}

}  // namespace

// 0x71009f0a84
void MapOpenComponent::calc() {
    s32 shapeCount = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        if (m_IsEnabled) {
            nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
            s32 materialIndex = g3dModel->GetShape(i)->GetResource()->GetMaterialIndex();
            nn::g3d::MaterialObj* material =
                static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
            s32 param = material->FindShaderParamIndex("emission");
            f32 base = param >= 0 ? *static_cast<const f32*>(material->GetShaderParam(param)) : 0.0f;
            f32 scale = m_EmissionScale;
            f32 offset = m_EmissionOffset;
            m_Model->setShapeEffectParams(i, base, scale, offset);
            nn::util::Vector3fType value;
            value._v = nn::util::neon::VectorSet(base, scale, offset);
            g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
            materialIndex = g3dModel->GetShape(i)->GetResource()->GetMaterialIndex();
            util::SetMaterialParam(m_Model, m_Model->m_Materials[materialIndex]->m_Res->GetName(), "emission", value);
        }
        m_Model->setShapeEffectParams(i, m_IsEnabled ? 1.0f : 0.0f, 0.0f, 0.0f);
        m_Model->setShapeClipParams(i, ToLinear(vgetq_lane_f32(m_Color._v, 0)),
                                    ToLinear(vgetq_lane_f32(m_Color._v, 1)),
                                    ToLinear(vgetq_lane_f32(m_Color._v, 2)), m_Alpha);
    }
}

}  // namespace gfx
