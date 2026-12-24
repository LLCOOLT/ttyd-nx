// gfx::HighlightCoatingComponent (its empty destructor is in model_component.cpp).

#include <cstring>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "gfx/srt.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace nn {
namespace g3d {

/** The SDK's lookup: a missing name is the index -1. */
inline const ResUserData* ResBone::FindUserDataInline(const char* name) const {
    if (m_pUserDataDic == nullptr) {
        return nullptr;
    }
    int index = m_pUserDataDic->FindIndex(name);
    if (index == -1 || m_pUserDataArray == nullptr) {
        return nullptr;
    }
    return &m_pUserDataArray[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

HighlightCoatingComponent::~HighlightCoatingComponent() {}

/**
 * Writes m_BasePos, moved by the model's world matrix, to the effect parameters of the shapes of render
 * category RENDER_CATEGORY.
 */
void HighlightCoatingComponent::calc() {
    float32x4_t base = m_BasePos._v;
    float32x4x4_t world = m_Model->m_Srt->m_WorldMatrix._m;
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        if (m_Model->m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY) {
            float32x4_t pos = nn::util::neon::VectorTransform(base, world);
            m_Model->setShapeEffectParams(i, vgetq_lane_f32(pos, 0), vgetq_lane_f32(pos, 1), vgetq_lane_f32(pos, 2));
        }
    }
}

/** Remembers the model and where its bone with the user data "Coating" = "HighlightBasePos" is. */
// FAKE: noinline: the original calls it out of line from DefaultObj::_createComponents, where the link-time
// inliner would fold it in.
__attribute__((noinline)) void HighlightCoatingComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    m_BasePos._v = vdupq_n_f32(0.0f);
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    const nn::g3d::ResSkeleton* skeleton = res->GetSkeleton();
    for (s32 i = 0; i < skeleton->GetBoneCount(); i++) {
        const nn::g3d::ResBone* bone = skeleton->GetBone(i);
        const nn::g3d::ResUserData* data = bone->FindUserDataInline("Coating");
        if (data != nullptr && strcmp(data->GetString()[0]->chars, "HighlightBasePos") == 0) {
            const nn::util::Float3& translate = bone->GetTranslate();
            float32x2_t xy = vld1_f32(&translate.x);
            u32 zBits;
            memcpy(&zBits, &translate.z, sizeof(zBits));
            m_BasePos._v = vcombine_f32(xy, vcreate_f32(zBits));
            return;
        }
    }
}

}  // namespace gfx
