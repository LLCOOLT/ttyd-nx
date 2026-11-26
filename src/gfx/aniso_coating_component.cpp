// gfx::AnisoCoatingComponent.

#include "gfx/aniso_coating_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

AnisoCoatingComponent::~AnisoCoatingComponent() {}

void AnisoCoatingComponent::calc() {
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
        s32 materialIndex = (res->GetShape(0) + i)->GetMaterialIndex();
        if (m_Materials.find(materialIndex) == m_Materials.end()) {
            continue;
        }
        f32 effect0 = m_Materials[materialIndex].m_Effect[0];
        f32 effect1 = m_Materials[materialIndex].m_Effect[2];
        f32 effect2 = m_Materials[materialIndex].m_Effect[1];
        f32 clip0 = m_Materials[materialIndex].m_Clip[0];
        f32 clip1 = m_Materials[materialIndex].m_Clip[1];
        f32 clip2 = m_Materials[materialIndex].m_Clip[2];
        f32 clip3 = m_Materials[materialIndex].m_Clip[3];
        m_Model->setShapeEffectParams(i, effect0, effect1, effect2);
        m_Model->setShapeClipParams(i, clip0, clip1, clip2, clip3);
    }
}

}  // namespace gfx
