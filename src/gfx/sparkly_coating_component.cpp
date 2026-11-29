// gfx::SparklyCoatingComponent.

#include <cstring>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace gfx {

SparklyCoatingComponent::~SparklyCoatingComponent() {}

// Sets the effect parameters of shape `shapeIndex` of `model` from the vector `v`.
static inline void SetShapeEffectParams(models::DefaultObj* model, size_t shapeIndex, float32x4_t v) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = vgetq_lane_f32(v, 0);
    draw->m_Params->m_EffectParams[1] = vgetq_lane_f32(v, 1);
    draw->m_Params->m_EffectParams[2] = vgetq_lane_f32(v, 2);
    draw->m_ParamsWriteCount = 2;
}

// Sets the clip parameters of shape `shapeIndex` of `model` from the vector `v`, with w 0.
static inline void SetShapeClipParams(models::DefaultObj* model, size_t shapeIndex, float32x4_t v) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = vgetq_lane_f32(v, 0);
    draw->m_Params->m_ClipParams[1] = vgetq_lane_f32(v, 1);
    draw->m_Params->m_ClipParams[2] = vgetq_lane_f32(v, 2);
    draw->m_Params->m_ClipParams[3] = 0.0f;
    draw->m_ParamsWriteCount = 2;
}

void SparklyCoatingComponent::calc() {
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        if (m_Model->m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY) {
            float32x4_t begin = m_GradBegin._v;
            float32x4_t end = m_GradEnd._v;
            SetShapeEffectParams(m_Model, i, begin);
            SetShapeClipParams(m_Model, i, end);
        }
    }
}

// 0x71003ae738
void SparklyCoatingComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    const nn::g3d::ResSkeleton* skeleton = res->GetSkeleton();
    for (s32 i = 0; i < skeleton->GetBoneCount(); i++) {
        const nn::g3d::ResBone* bone = skeleton->GetBone(i);
        const nn::g3d::ResUserData* data = bone->FindUserData("Coating");
        if (data == nullptr) {
            continue;
        }
        const char* value = data->GetString()[0]->chars;
        nn::util::Vector3f* target;
        if (strcmp(value, "GradBegin") == 0) {
            target = &m_GradBegin;
        } else if (strcmp(value, "GradEnd") == 0) {
            target = &m_GradEnd;
        } else {
            continue;
        }
        nn::util::VectorLoad(target, bone->GetTranslate());
    }
}

}  // namespace gfx
