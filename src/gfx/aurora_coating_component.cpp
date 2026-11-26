// gfx::AuroraCoatingComponent.

#include "gfx/aurora_coating_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

AuroraCoatingComponent::AuroraCoatingComponent() : m_Model(nullptr), m_Shapes(1) {
    m_Shader = std::make_shared<Shader>("aurora_sheet", "aurora_coating");
}

AuroraCoatingComponent::~AuroraCoatingComponent() {}

// Sets the effect parameters of shape `shapeIndex` of `model`.
static inline void SetShapeEffectParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

// Sets the clip parameters of shape `shapeIndex` of `model`.
static inline void SetShapeClipParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z, f32 w) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = x;
    draw->m_Params->m_ClipParams[1] = y;
    draw->m_Params->m_ClipParams[2] = z;
    draw->m_Params->m_ClipParams[3] = w;
    draw->m_ParamsWriteCount = 2;
}

void AuroraCoatingComponent::calc() {
    f32 effectX = m_EffectX;
    f32 effectY = m_EffectY ? 1.0f : 0.0f;
    f32 effectZ = m_EffectZ;
    f32 clipX = m_ClipX;
    f32 clipY = m_ClipYZW[0];
    f32 clipZ = m_ClipYZW[1];
    f32 clipW = m_ClipYZW[2];
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        if (m_Shapes[i]) {
            SetShapeEffectParams(m_Model, i, effectX, effectY, effectZ);
            SetShapeClipParams(m_Model, i, clipX, clipY, clipZ, clipW);
        }
    }
}

void AuroraCoatingComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (m_Shapes[shapeIndex] && variant == 0) {
        m_Shader->m_Program->Load(&buffer.current());
    }
}

}  // namespace gfx
