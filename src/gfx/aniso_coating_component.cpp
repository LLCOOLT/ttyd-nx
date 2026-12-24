// gfx::AnisoCoatingComponent: writes per-material settings of the anisotropic coating to the shapes' effect
// and clip parameters.

#include "gfx/aniso_coating_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

// FAKE: defined here and not in the header, so that it is only inlined at the link.
AnisoCoatingComponent::AnisoCoatingComponent() = default;

AnisoCoatingComponent::~AnisoCoatingComponent() {}

/** Writes the settings of each shape's material, if it has some. */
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

/**
 * Binds the component to `model` and reads the settings of shape `shapeIndex`'s material, once per material
 * (DefaultObj::_createComponents).
 */
void AnisoCoatingComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    m_Model = model;
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    s32 materialIndex = res->GetShape(shapeIndex)->GetMaterialIndex();
    m_MaterialIndex = materialIndex;
    if (m_Materials.find(materialIndex) != m_Materials.end()) {
        return;
    }
    const nn::g3d::ResMaterial* material =
        static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetMaterial(materialIndex);
    f32 loopTime = 1.5f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("LoopTime")) {
        loopTime = data->GetFloat()[0];
    }
    f32 highLightTime = 1.5f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("HighLightTime")) {
        highLightTime = data->GetFloat()[0];
    }
    f32 startAngle = 0.0f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("StartAngle")) {
        startAngle = data->GetFloat()[0];
    }
    f32 endAngle = 360.0f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("EndAngle")) {
        endAngle = data->GetFloat()[0];
    }
    f32 changeIntensity = 0.0f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("ChangeIntensity")) {
        changeIntensity = data->GetFloat()[0];
    }
    f32 directSpecularIntensity = 1.0f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("DirectSpecularIntensity")) {
        directSpecularIntensity = data->GetFloat()[0];
    }
    f32 fakeViewIntensity = 0.0f;
    if (const nn::g3d::ResUserData* data = material->FindUserData("FakeViewIntensity")) {
        fakeViewIntensity = data->GetFloat()[0];
    }
    MaterialParams& params = m_Materials[materialIndex];
    params.m_Effect[0] = loopTime;
    params.m_Effect[1] = highLightTime;
    params.m_Effect[2] = changeIntensity;
    params.m_Clip[0] = startAngle;
    params.m_Clip[1] = endAngle;
    params.m_Clip[2] = directSpecularIntensity;
    params.m_Clip[3] = fakeViewIntensity;
    params.reserved_1c = 0.0f;
}

}  // namespace gfx
