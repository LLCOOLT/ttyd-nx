// gfx::AuroraSheetComponent: sets the constants of the shapes of a model whose material uses the
// "aurora_sheet" shader archive. The model's component factory makes it.

#include "gfx/aurora_sheet_component.h"

#include <cstring>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

// FAKE: defined here and not in the header, so that it is only inlined at the link.
AuroraSheetComponent::AuroraSheetComponent() = default;

AuroraSheetComponent::~AuroraSheetComponent() {}

/** Sets the clip parameters of shape `shapeIndex` of `model`. */
static inline void SetShapeClipParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z, f32 w) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = x;
    draw->m_Params->m_ClipParams[1] = y;
    draw->m_Params->m_ClipParams[2] = z;
    draw->m_Params->m_ClipParams[3] = w;
    draw->m_ParamsWriteCount = 2;
}

/** Sets the effect parameters of shape `shapeIndex` of `model`. */
static inline void SetShapeEffectParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

/** Writes the settings to the clip and effect parameters of every "aurora_sheet" shape. */
void AuroraSheetComponent::calc() {
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = g3dModel->GetShape(i)->GetResource()->GetMaterialIndex();
        std::string archive(m_Model->m_Materials[materialIndex]->m_ShaderAssign->GetShaderArchiveName());
        if (std::strcmp("aurora_sheet", archive.c_str()) == 0) {
            f32 clipX = m_ClipX;
            f32 clipY = m_ClipY;
            f32 clipZ = m_ClipZ;
            f32 enable = static_cast<f32>(m_Enable);
            SetShapeClipParams(m_Model, i, clipX, clipY, clipZ, enable);
            SetShapeEffectParams(m_Model, i, static_cast<f32>(m_EffectX), m_EffectY, m_EffectZ);
        }
    }
}

/** Has nothing to bind before a shape is drawn. */
void AuroraSheetComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

}  // namespace gfx
