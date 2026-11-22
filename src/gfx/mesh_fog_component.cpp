// gfx::MeshFogComponent.

#include "gfx/mesh_fog_component.h"

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

static nn::g3d::ModelObj* GetG3dModel(models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
}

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

}  // namespace gfx
