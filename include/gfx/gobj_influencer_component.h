#pragma once

// gfx::GobjInfluencerComponent: lets bones of a model push the "Grass" render object's grass
// aside. Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Lets bones of a model push the grass aside. */
class GobjInfluencerComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0xc;
    GobjInfluencerComponent();
    ~GobjInfluencerComponent() override;
    /**
     * Hands the position of each visible bone of m_Bones, with its radius, to the grass.
     */
    void calc() override;
    /** Binds the component to `model` and takes the bones and their radii. */
    void initialize(models::DefaultObj* model, const std::vector<s32>& bones, const std::vector<f32>& radii);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<s32> m_Bones;               // 0x10
    std::vector<f32> m_Radii;               // 0x28: one per bone
};
static_assert(sizeof(GobjInfluencerComponent) == 0x40, "GobjInfluencerComponent layout");
static_assert(offsetof(GobjInfluencerComponent, m_Model) == 0x8, "GobjInfluencerComponent layout");
static_assert(offsetof(GobjInfluencerComponent, m_Radii) == 0x28, "GobjInfluencerComponent layout");

}  // namespace gfx
