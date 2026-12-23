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

/** An sRGB channel made linear. */
inline f32 ToLinear(f32 value) {
    if (value <= 0.04045f) {
        return value / 12.92f;
    }
    return std::pow((value + 0.055f) / 1.055f, 2.4f);
}

/** Gives the effect parameters of one shape, sent to the GPU for the next two frames. */
inline void SetShapeEffectParams64(models::DefaultObj* model, f32 x, s64 shapeIndex, f32 y, f32 z) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

/** Gives the clip parameters of one shape, sent to the GPU for the next two frames. */
inline void SetShapeClipParams64(models::DefaultObj* model, s64 shapeIndex, f32 x, f32 y, f32 z, f32 w) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = x;
    draw->m_Params->m_ClipParams[1] = y;
    draw->m_Params->m_ClipParams[2] = z;
    draw->m_Params->m_ClipParams[3] = w;
    draw->m_ParamsWriteCount = 2;
}

}  // namespace

/**
 * Writes the effect parameters and the linear colour of every shape and, while enabled, the materials'
 * "emission".
 */
void MapOpenComponent::calc() {
    s32 shapeCount = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        f32 p0;
        s64 idx;
        if (m_IsEnabled) {
            nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
            s32 materialIndex = g3dModel->GetShape(i)->GetResource()->GetMaterialIndex();
            nn::g3d::MaterialObj* material =
                static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetMaterial(materialIndex);
            s32 param = material->FindShaderParamIndex("emission");
            f32 base = 0.0f;
            if (param >= 0) {
                // FAKE: `res` is bound to x8, the register it has in the original.
                register const nn::g3d::ResMaterial* res asm("x8") = material->GetResource();
                register const u8* src asm("x10") = static_cast<const u8*>(material->GetSrcParam());
                FAKE_VALUE2(res, src);
                base = *reinterpret_cast<const f32*>(src + res->GetShaderParam(param)->GetSrcOffset());
            }
            f32 scale = m_EmissionScale;
            f32 offset = m_EmissionOffset;
            m_Model->setShapeEffectParams(i, base, scale, offset);
            nn::util::Vector3fType value;
            value._v = nn::util::neon::VectorSet(base, scale, offset);
            g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
            materialIndex = g3dModel->GetShape(i)->GetResource()->GetMaterialIndex();
            const auto& materials = m_Model->m_Materials;
            util::SetMaterialParam(m_Model, materials[materialIndex]->m_Res->GetName(), "emission", value);
            // FAKE: branch weight: it decides the order of the blocks.
            if (__builtin_expect_with_probability(m_IsEnabled, 1, 0.6)) {
                p0 = 1.0f;
                idx = i;
                goto apply;
            }
            idx = static_cast<s32>(__builtin_annotation(i, "fake"));
        } else {
            idx = i;
        }
        // FAKE: an empty asm, so that the code before and after it is not merged or moved.
        FAKE_BARRIER();
        p0 = 0.0f;
    apply:
        SetShapeEffectParams64(m_Model, p0, idx, 0.0f, 0.0f);
        f32 r = ToLinear(vgetq_lane_f32(m_Color._v, 0));
        f32 g = ToLinear(vgetq_lane_f32(m_Color._v, 1));
        f32 b = ToLinear(vgetq_lane_f32(m_Color._v, 2));
        SetShapeClipParams64(m_Model, idx, r, g, b, m_Alpha);
    }
}

/** The same helper again for the functions below. */
inline void SetShapeEffectParams64(models::DefaultObj* model, f32 x, s64 shapeIndex, f32 y, f32 z) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

/** The same helper again for the functions below. */
inline void SetShapeClipParams64(models::DefaultObj* model, s64 shapeIndex, f32 x, f32 y, f32 z, f32 w) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = x;
    draw->m_Params->m_ClipParams[1] = y;
    draw->m_Params->m_ClipParams[2] = z;
    draw->m_Params->m_ClipParams[3] = w;
    draw->m_ParamsWriteCount = 2;
}

}  // namespace gfx
