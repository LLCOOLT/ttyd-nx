// gfx::GobjInfluencerComponent.

#include "gfx/gobj_influencer_component.h"

#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {

// FAKE: defined here and not in the header: inlined into DefaultObj::_createComponents at link time.
GobjInfluencerComponent::GobjInfluencerComponent() = default;

GobjInfluencerComponent::~GobjInfluencerComponent() {}

/** Inlined into its one caller, DefaultObj::_createComponents; the two vector assignments stay here. */
void GobjInfluencerComponent::initialize(models::DefaultObj* model, const std::vector<s32>& bones,
                                         const std::vector<f32>& radii) {
    m_Model = model;
    m_Bones = bones;
    m_Radii = radii;
}

/** Hands the position of each visible bone of m_Bones, with its radius, to the grass. */
void GobjInfluencerComponent::calc() {
    const nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    const nn::util::MatrixRowMajor4x3fType* world = model->GetSkeleton()->GetWorldMtxArray();
    for (size_t i = 0; i < m_Bones.size(); i++) {
        s32 bone = m_Bones[i];
        f32 radius = m_Radii[i];
        if (!static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->IsBoneVisible(bone)) {
            continue;
        }
        nn::util::Vector3f position = nn::util::Vector3f::Zero();
        nn::util::MatrixGetAxisW(&position, world[bone]);
        GrassDrawObj* grass = g_Manager->m_GobjManager->m_Manager->m_Renderer->find<GrassDrawObj>("Grass");
        if (grass != nullptr) {
            // The position is passed as the Vector3f it is; addInfluencer reads its x, y and z.
            grass->addInfluencer(reinterpret_cast<const nn::util::Float3&>(position), radius, 1);
        }
    }
}

}  // namespace gfx
