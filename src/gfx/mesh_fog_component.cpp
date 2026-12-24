// gfx::MeshFogComponent: a fog range for some of a model's shapes, written to their effect parameters each
// frame.

#include "gfx/mesh_fog_component.h"

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResUserData.h"

namespace gfx {

/** The g3d model behind a model object. */
static nn::g3d::ModelObj* GetG3dModel(models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
}

// FAKE: defined here and not in the header, so that it is only inlined at the link.
MeshFogComponent::MeshFogComponent() = default;

MeshFogComponent::~MeshFogComponent() {}

/** Writes each listed shape's range. */
void MeshFogComponent::calc() {
    for (size_t i = 0; i < GetG3dModel(m_Model)->GetShapeCount(); i++) {
        std::vector<ShapeFog>::iterator it = std::find_if(m_ShapeFogs.begin(), m_ShapeFogs.end(),
                                                          [i](const ShapeFog& fog) { return fog.m_ShapeIndex == i; });
        if (it != m_ShapeFogs.end()) {
            f32 start = it->m_Start;
            f32 end = it->m_End;
            models::ShapeDraw* draw = m_Model->m_ShapeDraws[i].get();
            draw->m_Params->m_EffectParams[0] = start;
            draw->m_Params->m_EffectParams[1] = end;
            draw->m_Params->m_EffectParams[2] = 0.0f;
            draw->m_ParamsWriteCount = 2;
        }
    }
}

/**
 * Adds the fog range of shape `shapeIndex` of `model` from the user data of its shape's bone "MeshFogParams"
 * (start, end); the first call binds the component to the model.
 */
void MeshFogComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    nn::g3d::ModelObj* g3d = GetG3dModel(m_Model);
    s32 boneIndex = g3d->GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResBone* bone = res->GetSkeleton()->GetBone(boneIndex);
    const f32* p = bone->GetUserData(bone->FindUserDataIndexUnverified("MeshFogParams"))->GetFloat();
    m_ShapeFogs.push_back({static_cast<u32>(shapeIndex), p[0], p[1]});
}

}  // namespace gfx
