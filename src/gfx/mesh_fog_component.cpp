// gfx::MeshFogComponent.

#include "gfx/mesh_fog_component.h"

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

static nn::g3d::ModelObj* GetG3dModel(models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
}

// Out of line (docs/FAKES.md, the components' destructors): inlined into
// DefaultObj::_createComponents at link time.
MeshFogComponent::MeshFogComponent() = default;

MeshFogComponent::~MeshFogComponent() {}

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

// Adds the fog range of shape `shapeIndex` of `model` from the user data of its shape's bone
// "MeshFogParams" (start, end); the first call binds the component to the model.
// TODO: main inlines the bone's user data lookup (ResBone::FindUserData) here; the out-of-line copy
// is called in this build.
// 0x7100949174
void MeshFogComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    nn::g3d::ModelObj* g3d = GetG3dModel(m_Model);
    s32 boneIndex = g3d->GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResBone* bone = res->GetSkeleton()->GetBone(boneIndex);
    const f32* p = bone->FindUserData("MeshFogParams")->GetFloat();
    ShapeFog fog;
    fog.m_ShapeIndex = shapeIndex;
    fog.m_Start = p[0];
    fog.m_End = p[1];
    m_ShapeFogs.push_back(fog);
}

}  // namespace gfx
